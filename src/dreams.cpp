#include "dreams.hpp"
#include "common.hpp"
#include "dreams_html.hpp"
#include "gamefiles.hpp"
#include "marker.hpp"

#include <android/looper.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <csignal>
#include <cstdarg>
#include <cstring>
#include <exception>
#include <fstream>
#include <nlohmann/json.hpp>
#include <thread>
#include <unordered_set>

namespace fs = std::filesystem;

namespace gvidra {
namespace {
JavaVM *gVm = nullptr;
int gTimer = -1;
jobject gActivity = nullptr, gDialog = nullptr, gWeb = nullptr;
bool gEmbedded = false, gShown = false, gArmed = true, gReady = false, gPendingShow = false;  // page readiness
int64_t gPressAt = 0;  // when to press a control on the Play screen
float gPressX = 0.5f, gPressY = 0.5f;  // share of the screen
int64_t gBackAt = 0, gLinkAt = 0, gGone = 0, gCloseBackAt = 0;  // back timing for close and deep links
std::string gLink;
int64_t gCheckAt = 0;    // when to verify that the press worked
int64_t gPreloadSince = 0;  // avoid constructing WebView during the first title-screen frames
std::string gLastTitle;
std::mutex gPingLock;
std::string gPingId, gPingText;
std::mutex gFeedLock;
std::string gFeedData;
std::atomic<bool> gFeedBusy{false}, gFeedReady{false};

bool fine(JNIEnv *e) {
  if (!e->ExceptionCheck()) return true;
  e->ExceptionDescribe();
  e->ExceptionClear();
  return false;
}
jmethodID method(JNIEnv *e, jobject o, const char *name, const char *sig) {
  jmethodID m = e->GetMethodID(e->GetObjectClass(o), name, sig);
  return fine(e) ? m : nullptr;
}
void run(JNIEnv *e, jobject o, const char *name, const char *sig, ...) {
  if (!o) return;
  if (jmethodID m = method(e, o, name, sig)) {
    va_list a;
    va_start(a, sig);
    e->CallVoidMethodV(o, m, a);
    va_end(a);
    fine(e);
  }
}
jobject get(JNIEnv *e, jobject o, const char *name, const char *sig, ...) {
  if (!o) return nullptr;
  jmethodID m = method(e, o, name, sig);
  if (!m) return nullptr;
  va_list a;
  va_start(a, sig);
  jobject r = e->CallObjectMethodV(o, m, a);
  va_end(a);
  return fine(e) ? r : nullptr;
}
bool is(JNIEnv *e, jobject o, const char *name) {
  if (!o) return false;
  jmethodID m = method(e, o, name, "()Z");
  if (!m) return false;
  const bool r = e->CallBooleanMethod(o, m);
  return fine(e) && r;
}
std::string utf(JNIEnv *e, jobject s) {
  if (!s) return {};
  const char *c = e->GetStringUTFChars(static_cast<jstring>(s), nullptr);
  std::string r = c ? c : "";
  if (c) e->ReleaseStringUTFChars(static_cast<jstring>(s), c);
  return r;
}
// NewStringUTF aborts on 4-byte characters (emoji), so build from bytes.
jstring jstr(JNIEnv *e, const std::string &s) {
  jbyteArray b = e->NewByteArray(jsize(s.size()));
  e->SetByteArrayRegion(b, 0, jsize(s.size()), reinterpret_cast<const jbyte *>(s.data()));
  jclass c = e->FindClass("java/lang/String");
  return static_cast<jstring>(e->NewObject(c, e->GetMethodID(c, "<init>", "([BLjava/lang/String;)V"), b,
                                           e->NewStringUTF("UTF-8")));
}
std::string jsText(const std::string &s) {
  return nlohmann::json(s).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

// The resumed game activity, never the loading screen (it goes away under us).
jobject currentActivity(JNIEnv *e) {
  jclass at = e->FindClass("android/app/ActivityThread");
  if (!fine(e)) return nullptr;
  jobject thread = e->CallStaticObjectMethod(
      at, e->GetStaticMethodID(at, "currentActivityThread", "()Landroid/app/ActivityThread;"));
  if (!fine(e) || !thread) return nullptr;
  jfieldID f = e->GetFieldID(at, "mActivities", "Landroid/util/ArrayMap;");
  if (!fine(e)) return nullptr;
  jobject map = e->GetObjectField(thread, f);
  jmethodID size = method(e, map, "size", "()I");
  if (!size) return nullptr;
  for (int i = 0, n = e->CallIntMethod(map, size); i < n; ++i) {
    jobject rec = get(e, map, "valueAt", "(I)Ljava/lang/Object;", i);
    if (!rec) continue;
    jclass rc = e->GetObjectClass(rec);
    jfieldID paused = e->GetFieldID(rc, "paused", "Z");
    if (!fine(e) || e->GetBooleanField(rec, paused)) continue;
    jfieldID af = e->GetFieldID(rc, "activity", "Landroid/app/Activity;");
    if (!fine(e)) continue;
    jobject activity = e->GetObjectField(rec, af);
    if (!activity || is(e, activity, "isFinishing") || is(e, activity, "isDestroyed")) continue;
    const std::string name = utf(e, get(e, e->GetObjectClass(activity), "getName", "()Ljava/lang/String;"));
    if (name.find("Loading") == std::string::npos) return activity;
  }
  return nullptr;
}

void toast(JNIEnv *e, const char *text) {
  jclass c = e->FindClass("android/widget/Toast");
  jobject t = e->CallStaticObjectMethod(
      c, e->GetStaticMethodID(c, "makeText",
                              "(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;"),
      currentActivity(e), e->NewStringUTF(text), 1);
  if (fine(e)) run(e, t, "show", "()V");
}
void js(JNIEnv *e, const std::string &code) {
  run(e, gWeb, "evaluateJavascript", "(Ljava/lang/String;Landroid/webkit/ValueCallback;)V", jstr(e, code),
      static_cast<jobject>(nullptr));
}

std::string slurp(const fs::path &p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
std::string base64(const std::string &in) {
  static const char *t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  unsigned v = 0;
  int bits = -6;
  for (unsigned char c : in) {
    v = (v << 8) | c;
    for (bits += 8; bits >= 0; bits -= 6) out += t[(v >> bits) & 63];
  }
  if (bits > -6) out += t[((v << 8) >> (bits + 8)) & 63];
  while (out.size() % 4) out += '=';
  return out;
}
// One little-endian number out of level.dat, found by tag type and name.
int64_t tag(const std::string &dat, char type, const std::string &name, size_t bytes) {
  std::string key{type, char(name.size()), '\0'};
  key += name;
  const size_t at = dat.find(key);
  int64_t v = 0;
  if (at != std::string::npos && at + key.size() + bytes <= dat.size())
    std::memcpy(&v, dat.data() + at + key.size(), bytes);
  return v;
}

std::string menuData() {
  auto worlds = nlohmann::json::array();
  std::string servers;
  std::unordered_set<std::string> seenServers;
  size_t serverCount = 0, iconBudget = 1'500'000;
  auto appendServers = [&](const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
      std::error_code ec;
      const bool present = fs::exists(file, ec);
      if (ec) logLine("dreams: cannot inspect server list %s (error %d)", file.c_str(), ec.value());
      else if (present) logLine("dreams: server list exists but cannot be opened: %s", file.c_str());
      else logLine("dreams: server list not found: %s", file.c_str());
      return;
    }
    size_t localCount = 0;
    for (std::string line; std::getline(in, line);) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
      while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.erase(line.begin());
      if (line.empty()) continue;
      // Keep the complete saved-server record (name/address/port may contain punctuation).
      std::string key = line;
      std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(std::tolower(c)); });
      if (!seenServers.insert(key).second) continue;
      servers += line + "\n";
      ++serverCount;
      ++localCount;
    }
    logLine("dreams: read %zu saved server rows from %s", localCount, file.c_str());
  };
  const auto roots = gameFolders();
  for (const auto &root : roots) {
    std::error_code ec;
    for (fs::directory_iterator it(root / "minecraftWorlds", ec), end; !ec && it != end; it.increment(ec)) {
      const std::string dat = slurp(it->path() / "level.dat");
      if (dat.empty()) continue;
      std::string name = slurp(it->path() / "levelname.txt");
      name = name.substr(0, name.find_first_of("\r\n"));
      nlohmann::json w = {{"id", it->path().filename().string()},
                          {"n", name},
                          {"m", tag(dat, 3, "GameType", 4)},
                          {"t", tag(dat, 4, "LastPlayed", 8)}};
      const auto iconPath = it->path() / "world_icon.jpeg";
      std::error_code iconEc;
      const auto iconSize = fs::file_size(iconPath, iconEc);
      if (!iconEc && iconSize > 0 && iconSize <= 100000 && iconSize <= iconBudget) {
        const std::string icon = slurp(iconPath);
        if (!icon.empty()) { w["i"] = base64(icon); iconBudget -= icon.size(); }
      }
      worlds.push_back(std::move(w));
    }
    appendServers(root / "minecraftpe" / "external_servers.txt");
  }
  // Google Play Minecraft keeps a separate Android/data tree from LeviLauncher.
  // Read only its server file as an additional source; never include its worlds in the active launcher list.
  const fs::path playStoreServers = "/storage/emulated/0/Android/data/com.mojang.minecraftpe/files/games/com.mojang/minecraftpe/external_servers.txt";
  appendServers(playStoreServers);
  logLine("dreams: %zu worlds, %zu distinct saved-server records, %zu data roots", worlds.size(), serverCount, roots.size());
  const nlohmann::json data = {{"w", worlds}, {"s", servers}, {"cf", dreamsConfig()}};
  return data.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

void prepareFeed() {
  if (gFeedReady.load(std::memory_order_acquire) || gFeedBusy.exchange(true, std::memory_order_acq_rel)) return;
  try {
    std::thread([] {
      std::string data;
      try { data = menuData(); }
      catch (const std::exception &ex) {
        logLine("dreams: failed to read world list: %s", ex.what());
        data = R"({"w":[],"s":"","cf":"{}"})";
      }
      {
        std::lock_guard lock(gFeedLock);
        gFeedData = std::move(data);
      }
      gFeedReady.store(true, std::memory_order_release);
      gFeedBusy.store(false, std::memory_order_release);
    }).detach();
  } catch (const std::exception &ex) {
    logLine("dreams: could not start world-list worker: %s", ex.what());
    {
      std::lock_guard lock(gFeedLock);
      gFeedData = R"({"w":[],"s":"","cf":"{}"})";
    }
    gFeedReady.store(true, std::memory_order_release);
    gFeedBusy.store(false, std::memory_order_release);
  }
}

bool deliverFeed(JNIEnv *e) {
  if (!gFeedReady.exchange(false, std::memory_order_acq_rel)) return false;
  std::string data;
  {
    std::lock_guard lock(gFeedLock);
    data.swap(gFeedData);
  }
  js(e, "setW(" + data + ")");
  return true;
}

void visible(JNIEnv *e, bool on) { run(e, gWeb, "setVisibility", "(I)V", on ? 0 : 4); }

void drop(JNIEnv *e) {
  if (gEmbedded && gWeb) {
    jobject parent = get(e, gWeb, "getParent", "()Landroid/view/ViewParent;");
    run(e, parent, "removeView", "(Landroid/view/View;)V", gWeb);
  }
  if (gDialog) run(e, gDialog, "dismiss", "()V");  // a detached window only raises, and that is cleared
  for (jobject *ref : {&gDialog, &gWeb, &gActivity}) {
    if (*ref) e->DeleteGlobalRef(*ref);
    *ref = nullptr;
  }
  gShown = gReady = gPendingShow = false;
  gLastTitle.clear();
}

bool create(JNIEnv *e, jobject activity) {
  jclass dc = e->FindClass("android/app/Dialog");
  jclass wc = e->FindClass("android/webkit/WebView");
  jclass style = e->FindClass("android/R$style");
  const jint theme = e->GetStaticIntField(
      style, e->GetStaticFieldID(style, "Theme_Translucent_NoTitleBar_Fullscreen", "I"));
  // Inside the game's own window the launcher's floating menu stays on top.
  // A NativeActivity does not draw child views, so it keeps the dialog.
  jclass na = e->FindClass("android/app/NativeActivity");
  gEmbedded = !e->IsInstanceOf(activity, na);
  logLine("menu layer: %s", gEmbedded ? "game window" : "dialog (NativeActivity)");
  jobject dialog = gEmbedded ? nullptr : e->NewObject(dc, e->GetMethodID(dc, "<init>", "(Landroid/content/Context;I)V"), activity, theme);
  if (!fine(e) || (!gEmbedded && !dialog)) return false;
  jobject web = e->NewObject(wc, e->GetMethodID(wc, "<init>", "(Landroid/content/Context;)V"), activity);
  if (!fine(e) || !web) return false;
  jobject settingsObject = get(e, web, "getSettings", "()Landroid/webkit/WebSettings;");
  run(e, settingsObject, "setJavaScriptEnabled", "(Z)V", JNI_TRUE);
  run(e, settingsObject, "setDomStorageEnabled", "(Z)V", JNI_TRUE);
  run(e, settingsObject, "setSupportZoom", "(Z)V", JNI_FALSE);
  run(e, web, "setOverScrollMode", "(I)V", jint(2));
  run(e, web, "setVisibility", "(I)V", jint(4));  // keep the preloaded page hidden until its first frame is ready
  run(e, web, "setBackgroundColor", "(I)V", jint(0xff020206));
  std::string page = kDreamsHtml;
  run(e, web, "loadDataWithBaseURL",
      "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
      static_cast<jstring>(nullptr), jstr(e, page), e->NewStringUTF("text/html"), e->NewStringUTF("UTF-8"),
      static_cast<jstring>(nullptr));
  if (gEmbedded) {
    jobject content = get(e, activity, "findViewById", "(I)Landroid/view/View;", jint(0x01020002));
    jmethodID count = content ? method(e, content, "getChildCount", "()I") : nullptr;
    if (!count) return false;
    const jint n = e->CallIntMethod(content, count);
    run(e, content, "addView", "(Landroid/view/View;I)V", web, n > 0 ? 1 : 0);  // just above the game
  }
  run(e, dialog, "setContentView", "(Landroid/view/View;)V", web);
  run(e, dialog, "setCancelable", "(Z)V", JNI_FALSE);
  gActivity = e->NewGlobalRef(activity);
  gDialog = e->NewGlobalRef(dialog);
  gWeb = e->NewGlobalRef(web);
  return true;
}

void show(JNIEnv *e) {
  if (gEmbedded) {
    visible(e, true);
    gShown = true;
    return;
  }
  jobject window = get(e, gDialog, "getWindow", "()Landroid/view/Window;");
  run(e, window, "addFlags", "(I)V", 0x8);  // not focusable while appearing: bars stay hidden
  run(e, gDialog, "show", "()V");
  run(e, window, "setLayout", "(II)V", -1, -1);
  run(e, get(e, window, "getDecorView", "()Landroid/view/View;"), "setSystemUiVisibility", "(I)V", 5894);
  run(e, window, "clearFlags", "(I)V", 0x8);  // text fields need the keyboard
  gShown = true;
}
void hide(JNIEnv *e) {
  if (gEmbedded) visible(e, false);
  run(e, gDialog, "hide", "()V");
  gShown = false;
}

// Deep links go straight to the game activity.
void link(JNIEnv *e, const std::string &url) {
  jclass uc = e->FindClass("android/net/Uri");
  jobject uri = e->CallStaticObjectMethod(
      uc, e->GetStaticMethodID(uc, "parse", "(Ljava/lang/String;)Landroid/net/Uri;"), jstr(e, url));
  jclass ic = e->FindClass("android/content/Intent");
  jobject intent = e->NewObject(ic, e->GetMethodID(ic, "<init>", "(Ljava/lang/String;Landroid/net/Uri;)V"),
                                e->NewStringUTF("android.intent.action.VIEW"), uri);
  if (!fine(e)) return;
  get(e, intent, "setClass", "(Landroid/content/Context;Ljava/lang/Class;)Landroid/content/Intent;", gActivity,
      e->GetObjectClass(gActivity));
  run(e, gActivity, "onNewIntent", "(Landroid/content/Intent;)V", intent);
  logLine("dreams link: %s", url.c_str());
}
std::string encode(JNIEnv *e, const std::string &s) {
  jclass uc = e->FindClass("android/net/Uri");
  jobject r = e->CallStaticObjectMethod(
      uc, e->GetStaticMethodID(uc, "encode", "(Ljava/lang/String;)Ljava/lang/String;"), jstr(e, s));
  return fine(e) ? utf(e, r) : std::string();
}

// A real touch on our own window. Must not run on the main thread.
void tapThread(float x, float y) {
  JNIEnv *e = nullptr;
  if (gVm->AttachCurrentThread(&e, nullptr) != JNI_OK) return;
  jclass clock = e->FindClass("android/os/SystemClock");
  jclass motion = e->FindClass("android/view/MotionEvent");
  jclass inst = e->FindClass("android/app/Instrumentation");
  jobject instrumentation = e->NewObject(inst, e->GetMethodID(inst, "<init>", "()V"));
  jmethodID uptime = e->GetStaticMethodID(clock, "uptimeMillis", "()J");
  jmethodID obtain = e->GetStaticMethodID(motion, "obtain", "(JJIFFI)Landroid/view/MotionEvent;");
  jmethodID source = e->GetMethodID(motion, "setSource", "(I)V");
  jmethodID send = e->GetMethodID(inst, "sendPointerSync", "(Landroid/view/MotionEvent;)V");
  const jlong down = e->CallStaticLongMethod(clock, uptime);
  for (jint action = 0; action <= 1 && fine(e); ++action) {  // 0 down, 1 up
    if (action) usleep(70000);
    jobject event = e->CallStaticObjectMethod(motion, obtain, down, e->CallStaticLongMethod(clock, uptime),
                                              action, x, y, 0);
    e->CallVoidMethod(event, source, 0x1002);  // touchscreen
    e->CallVoidMethod(instrumentation, send, event);
    if (!fine(e)) logLine("dreams: the tap was refused");
  }
  gVm->DetachCurrentThread();
}

// The game only loads a world or server after the Play screen is closed.
void backThread() {
  JNIEnv *e = nullptr;
  if (gVm->AttachCurrentThread(&e, nullptr) != JNI_OK) return;
  jclass inst = e->FindClass("android/app/Instrumentation");
  jobject instrumentation = e->NewObject(inst, e->GetMethodID(inst, "<init>", "()V"));
  e->CallVoidMethod(instrumentation, e->GetMethodID(inst, "sendKeyDownUpSync", "(I)V"), 4);  // BACK
  if (!fine(e)) logLine("dreams: the back key was refused");
  gVm->DetachCurrentThread();
}
void leaveThenLink(JNIEnv *e, const std::string &url) {
  hide(e);
  gLink = url;
  gBackAt = nowMs() + 60;
}

// Surface pixels to screen pixels, then tap.
bool press(JNIEnv *e, const ButtonSpot &spot) {
  jobject window = get(e, currentActivity(e), "getWindow", "()Landroid/view/Window;");
  jobject decor = get(e, window, "getDecorView", "()Landroid/view/View;");
  if (!decor) return false;
  jmethodID width = method(e, decor, "getWidth", "()I"), height = method(e, decor, "getHeight", "()I");
  jmethodID location = method(e, decor, "getLocationOnScreen", "([I)V");
  if (!width || !height || !location) return false;
  const int w = e->CallIntMethod(decor, width), h = e->CallIntMethod(decor, height);
  jintArray at = e->NewIntArray(2);
  e->CallVoidMethod(decor, location, at);
  jint pos[2] = {0, 0};
  e->GetIntArrayRegion(at, 0, 2, pos);
  if (!fine(e) || w <= 0 || h <= 0 || spot.surfaceW <= 0 || spot.surfaceH <= 0) return false;
  std::thread(tapThread, pos[0] + spot.x * w / spot.surfaceW, pos[1] + spot.y * h / spot.surfaceH).detach();
  return true;
}

// Bedrock "unconnected ping": the server answers with its own MOTD.
void ping(std::string id) {
  std::string reply;
  const size_t colon = id.rfind(':');
  addrinfo hint{}, *found = nullptr;
  hint.ai_family = AF_INET;
  hint.ai_socktype = SOCK_DGRAM;
  if (colon != std::string::npos &&
      !getaddrinfo(id.substr(0, colon).c_str(), id.substr(colon + 1).c_str(), &hint, &found) && found) {
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    const timeval wait{3, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    const unsigned char packet[33] = {1,    0,    0,    0,    0,    0,    0,    0,    0,
                                      0x00, 0xff, 0xff, 0x00, 0xfe, 0xfe, 0xfe, 0xfe, 0xfd,
                                      0xfd, 0xfd, 0xfd, 0x12, 0x34, 0x56, 0x78, 'G',  'V'};
    unsigned char in[1500];
    sendto(fd, packet, sizeof packet, 0, found->ai_addr, found->ai_addrlen);
    const ssize_t n = recv(fd, in, sizeof in, 0);
    if (n > 35 && in[0] == 0x1c)
      reply.assign(reinterpret_cast<char *>(in) + 35, std::min<size_t>(size_t(n) - 35, (in[33] << 8) | in[34]));
    close(fd);
    freeaddrinfo(found);
  }
  std::lock_guard g(gPingLock);
  gPingId = id;
  gPingText = reply;
}

void command(JNIEnv *e, const std::string &c) {
  const auto rest = [&](const char *prefix, std::string &out) {
    if (c.rfind(prefix, 0) != 0) return false;
    out = c.substr(std::strlen(prefix));
    return true;
  };
  std::string v;
  logLine("dreams command: %.80s", c.c_str());
  if (c == "ready") {
    gReady = true;
    prepareFeed();
    if (!gShown) js(e, "document.body.className='closed'");
  } else if (rest("error:", v)) {
    logLine("dreams renderer error: %.180s", v.c_str());
  } else if (rest("servercount:", v)) {
    logLine("dreams: %s saved servers passed HTML validation", v.c_str());
  } else if (c == "close") {
    hide(e);
    gGone = nowMs();
    // Let WebView finish hiding before delivering Back to the underlying game screen.
    gPendingShow = false;
    gCloseBackAt = nowMs() + 90;
  } else if (rest("play:", v)) {
    leaveThenLink(e, "minecraft://?load=" + encode(e, v.substr(0, v.find('|'))));
  } else if (rest("server:", v)) {
    const size_t at = v.rfind(':');
    if (at != std::string::npos)
      leaveThenLink(e, "minecraft://connect/?serverUrl=" + v.substr(0, at) + "&serverPort=" + v.substr(at + 1));
  } else if (c == "tap:create") {
    hide(e);  // the Play screen below holds one button, in the centre
    gPressAt = nowMs() + 60;
    gPressX = gPressY = 0.5f;
  } else if (c == "tap:servers" || c == "tap:realms") {
    hide(e);
    gPressAt = nowMs() + 60;
    gPressX = c == "tap:servers" ? 0.17f : 0.83f;
    gPressY = 0.84f;
  } else if (rest("realm:", v)) {
    leaveThenLink(e, "minecraft://acceptRealmInvite?inviteID=" + encode(e, v));
  } else if (rest("add:", v)) {
    leaveThenLink(e, "minecraft://?addExternalServer=" + encode(e, v));
  } else if (rest("ping:", v)) {
    std::thread(ping, v).detach();
  } else if (rest("config:", v)) {
    setDreamsConfig(v);
  }
}

void tick(JNIEnv *e) {
  if (gCloseBackAt && nowMs() > gCloseBackAt) {
    gCloseBackAt = 0;
    std::thread(backThread).detach();  // one Back: Play screen -> title screen
  }
  if (gPressAt && nowMs() > gPressAt) {
    gPressAt = 0;
    press(e, ButtonSpot{gPressX, gPressY, 1.f, 1.f});
  }
  if (gBackAt && nowMs() > gBackAt) {
    gBackAt = 0;
    std::thread(backThread).detach();
    gLinkAt = nowMs() + 200;
  }
  if (gLinkAt && nowMs() > gLinkAt && gActivity) {
    gLinkAt = 0;
    link(e, gLink);
  }
  const bool world = settings().space && worldScreenOpen();
  const bool isTitle = settings().space && !world && startScreenOpen();
  if (isTitle) {
    if (!gPreloadSince) gPreloadSince = nowMs();
  } else {
    gPreloadSince = 0;
  }
  // Wait through the title's first animation frames before instantiating Android WebView.
  const bool preload = !gWeb && isTitle && gPreloadSince && nowMs() - gPreloadSince >= 320;
  if (!gWeb && !world && !preload) return;
  jobject activity = currentActivity(e);
  if (gWeb && activity && !e->IsSameObject(activity, gActivity)) drop(e);
  if (!gWeb) {  // construct and load the WebView after the title screen has settled
    if (!activity || !create(e, activity)) return;
    gPreloadSince = 0;
  }
  if (gReady) deliverFeed(e);  // do not call setW until the new WebView page has defined it
  if (!gShown) {
    if (world) gGone = 0;
    else if (!gGone) gGone = nowMs();
    else if (!gArmed && nowMs() - gGone > 180) {  // left the Play screen
      gArmed = true;
      gPendingShow = false;
      if (gReady) prepareFeed();
    }
    if (world && gArmed) {
      gArmed = false;
      if (gReady) {
        show(e);
        js(e, "snap=1;openMenu(0)");
      } else gPendingShow = true;
    }
    if (gPendingShow && world && gReady) {
      gPendingShow = false;
      show(e);
      js(e, "snap=1;openMenu(0)");
    }
  }
  std::string isTitle = utf(e, get(e, gWeb, "getTitle", "()Ljava/lang/String;"));
  const size_t mark = isTitle.rfind('#');
  if (mark != std::string::npos && isTitle != gLastTitle) {
    gLastTitle = title;
    command(e, title.substr(0, mark));
  }
  std::lock_guard g(gPingLock);
  if (!gPingId.empty()) {
    js(e, "setInfo(" + jsText(gPingId) + "," + jsText(gPingText) + ")");
    gPingId.clear();
  }
}

int onTimer(int fd, int, void *) {
  uint64_t n = 0;
  (void)read(fd, &n, sizeof n);
  JNIEnv *e = nullptr;
  if (gVm->GetEnv(reinterpret_cast<void **>(&e), JNI_VERSION_1_6) == JNI_OK && e->PushLocalFrame(64) == 0) {
    tick(e);
    e->PopLocalFrame(nullptr);
  }
  return 1;
}
void attach(int = 0) {
  if (ALooper *looper = ALooper_forThread())
    ALooper_addFd(looper, gTimer, ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, onTimer, nullptr);
}
}  // namespace

void startDreams(JavaVM *vm) {
  if (!vm || gTimer >= 0) return;
  gVm = vm;
  gTimer = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
  const itimerspec every{{0, 50000000}, {1, 0}};
  timerfd_settime(gTimer, 0, &every, nullptr);
  if (gettid() == getpid()) return attach();
  // Views belong to the main thread: run attach() there once.
  logLine("dreams: moving to the main thread");
  struct sigaction action {};
  action.sa_handler = attach;
  action.sa_flags = SA_RESTART;
  sigaction(SIGUSR2, &action, nullptr);
  syscall(SYS_tgkill, getpid(), getpid(), SIGUSR2);
}
void stopDreams() {
  if (gTimer < 0) return;
  close(gTimer);  // also leaves the looper
  gTimer = -1;
}
}  // namespace gvidra
