// The Dreams Menu: a WebView in a full-screen Dialog, driven from the main looper.
// The page talks to us through document.title ("command#counter").
#include "host.hpp"
#include "game_state.hpp"
#include "worlds.hpp"
#include "../common.hpp"
#include "../dlc.hpp"
#include "../screenmarker.hpp"
#include <nlohmann/json.hpp>
#include <android/looper.h>
#include <sys/timerfd.h>
#include <unistd.h>
#include <fstream>
#include <thread>

namespace fs = std::filesystem;
using Json = nlohmann::json;

namespace dreams {
namespace {
JavaVM *gVm = nullptr;
fs::path gDir;
ALooper *gLooper = nullptr;
int gTimer = -1;
jobject gActivity = nullptr, gDialog = nullptr, gWeb = nullptr;
std::atomic<bool> gEnabled{true}, gTransitions{true}, gWanted{false};
bool gShowing = false, gMini = false, gReady = false, gSuppressed = false, gFlying = false;
int64_t gUnseen = 0;
bool gReplaceVanilla = true;  // config key replaceVanillaScreens
std::string gLast;
std::mutex gReplyLock;
std::string gReply;  // JS produced by worker threads

bool failed(JNIEnv *e) {
  if (!e->ExceptionCheck()) return false;
  e->ExceptionDescribe();
  e->ExceptionClear();
  return true;
}
jmethodID method(JNIEnv *e, jobject o, const char *name, const char *sig) {
  jclass c = e->GetObjectClass(o);
  jmethodID m = e->GetMethodID(c, name, sig);
  e->DeleteLocalRef(c);
  return failed(e) ? nullptr : m;
}
template <class... A> void call(JNIEnv *e, jobject o, const char *name, const char *sig, A... args) {
  if (!o) return;
  if (auto m = method(e, o, name, sig)) e->CallVoidMethod(o, m, args...);
  failed(e);
}
template <class... A> jobject get(JNIEnv *e, jobject o, const char *name, const char *sig, A... args) {
  if (!o) return nullptr;
  auto m = method(e, o, name, sig);
  if (!m) return nullptr;
  jobject r = e->CallObjectMethod(o, m, args...);
  return failed(e) ? nullptr : r;
}
jstring text(JNIEnv *e, const std::string &s) {  // byte[] route: NewStringUTF breaks on emoji
  jbyteArray b = e->NewByteArray(jsize(s.size()));
  e->SetByteArrayRegion(b, 0, jsize(s.size()), reinterpret_cast<const jbyte *>(s.data()));
  jclass c = e->FindClass("java/lang/String");
  return static_cast<jstring>(
      e->NewObject(c, e->GetMethodID(c, "<init>", "([BLjava/lang/String;)V"), b, e->NewStringUTF("UTF-8")));
}
std::string str(JNIEnv *e, jobject s) {
  if (!s) return "";
  const char *c = e->GetStringUTFChars(static_cast<jstring>(s), nullptr);
  std::string out = c ? c : "";
  if (c) e->ReleaseStringUTFChars(static_cast<jstring>(s), c);
  return out;
}

jobject findActivity(JNIEnv *e) {
  jclass at = e->FindClass("android/app/ActivityThread");
  auto current = e->GetStaticMethodID(at, "currentActivityThread", "()Landroid/app/ActivityThread;");
  jobject thread = e->CallStaticObjectMethod(at, current);
  if (failed(e) || !thread) return nullptr;
  auto field = e->GetFieldID(at, "mActivities", "Landroid/util/ArrayMap;");
  if (failed(e) || !field) return nullptr;
  jobject map = e->GetObjectField(thread, field);
  auto size = method(e, map, "size", "()I");
  const int n = size ? e->CallIntMethod(map, size) : 0;
  for (int i = 0; i < n; ++i) {
    jobject record = get(e, map, "valueAt", "(I)Ljava/lang/Object;", i);
    if (!record) continue;
    jclass rc = e->GetObjectClass(record);
    auto paused = e->GetFieldID(rc, "paused", "Z");
    auto activity = e->GetFieldID(rc, "activity", "Landroid/app/Activity;");
    if (failed(e) || e->GetBooleanField(record, paused)) continue;
    jobject a = e->GetObjectField(record, activity);
    jobject cls = get(e, a, "getClass", "()Ljava/lang/Class;");
    const auto name = str(e, get(e, cls, "getName", "()Ljava/lang/String;"));
    if (name.find("mojang") != std::string::npos || name.find("inecraft") != std::string::npos) return a;
  }
  return nullptr;
}

void js(JNIEnv *e, const std::string &code) {
  call(e, gWeb, "evaluateJavascript", "(Ljava/lang/String;Landroid/webkit/ValueCallback;)V", text(e, code),
       jobject(nullptr));
}

bool create(JNIEnv *e) {
  jobject activity = findActivity(e);
  if (!activity) return false;
  gActivity = e->NewGlobalRef(activity);
  jclass webClass = e->FindClass("android/webkit/WebView");
  jobject web = e->NewObject(webClass, e->GetMethodID(webClass, "<init>", "(Landroid/content/Context;)V"), gActivity);
  if (failed(e) || !web) return false;
  jclass dialogClass = e->FindClass("android/app/Dialog");
  jclass style = e->FindClass("android/R$style");
  const jint theme = e->GetStaticIntField(style, e->GetStaticFieldID(style, "Theme_Translucent_NoTitleBar", "I"));
  jobject dialog = e->NewObject(dialogClass, e->GetMethodID(dialogClass, "<init>", "(Landroid/content/Context;I)V"),
                                gActivity, theme);
  if (failed(e) || !dialog) return false;
  gWeb = e->NewGlobalRef(web);
  gDialog = e->NewGlobalRef(dialog);
  jobject settings = get(e, gWeb, "getSettings", "()Landroid/webkit/WebSettings;");
  call(e, settings, "setJavaScriptEnabled", "(Z)V", JNI_TRUE);
  call(e, gWeb, "setBackgroundColor", "(I)V", 0);
  std::ifstream in(gDir / "builtin" / "menu.html", std::ios::binary);
  std::string html{std::istreambuf_iterator<char>(in), {}};
  // the page shows demo worlds unless this placeholder is filled
  if (const size_t at = html.find("/*W*/null"); at != std::string::npos) html.replace(at, 9, R"({"w":[],"s":""})");
  call(e, gWeb, "loadDataWithBaseURL",
       "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
       jstring(nullptr), text(e, html), text(e, "text/html"), text(e, "utf-8"), jstring(nullptr));
  call(e, gDialog, "setContentView", "(Landroid/view/View;)V", gWeb);
  call(e, gDialog, "setCancelable", "(Z)V", JNI_FALSE);
  return !html.empty();
}

// Full screen, or a small "back" button in the corner while vanilla screens are in use.
void layout(JNIEnv *e, bool mini) {
  gMini = mini;
  jobject window = get(e, gDialog, "getWindow", "()Landroid/view/Window;");
  if (!window) return;
  constexpr jint kNotFocusableNotModal = 0x8 | 0x20;
  call(e, window, mini ? "addFlags" : "clearFlags", "(I)V", kNotFocusableNotModal);
  call(e, window, "setGravity", "(I)V", 0x33);
  call(e, window, "setLayout", "(II)V", mini ? 130 : -1, mini ? 130 : -1);
  jobject decor = get(e, window, "getDecorView", "()Landroid/view/View;");
  call(e, decor, "setSystemUiVisibility", "(I)V", 0x1706);  // immersive
  js(e, mini ? "document.body.className='closed'" : "document.body.className=''");
}
void show(JNIEnv *e) {
  if (!gShowing) call(e, gDialog, "show", "()V");
  gShowing = true;
}
void hide(JNIEnv *e) {
  if (gShowing) call(e, gDialog, "hide", "()V");
  gShowing = gFlying = false;
}
void openNow(JNIEnv *e) {
  show(e);
  layout(e, false);
  const auto cfg = [] {
    std::ifstream in(gDir / "config" / "dreams.json");
    return std::string{std::istreambuf_iterator<char>(in), {}};
  }();
  js(e, "setW(" + menuData(cfg) + ");openMenu(0)");
}

void view(JNIEnv *e, const std::string &uri) {  // hand a minecraft:// link to the running activity
  jclass uriClass = e->FindClass("android/net/Uri");
  auto parse = e->GetStaticMethodID(uriClass, "parse", "(Ljava/lang/String;)Landroid/net/Uri;");
  jobject parsed = e->CallStaticObjectMethod(uriClass, parse, text(e, uri));
  jclass intentClass = e->FindClass("android/content/Intent");
  jobject intent = e->NewObject(intentClass,
      e->GetMethodID(intentClass, "<init>", "(Ljava/lang/String;Landroid/net/Uri;)V"),
      text(e, "android.intent.action.VIEW"), parsed);
  if (failed(e)) return;
  jobject cls = get(e, gActivity, "getClass", "()Ljava/lang/Class;");
  get(e, intent, "setClass", "(Landroid/content/Context;Ljava/lang/Class;)Landroid/content/Intent;", gActivity, cls);
  call(e, gActivity, "onNewIntent", "(Landroid/content/Intent;)V", intent);
}
std::string encode(JNIEnv *e, const std::string &s) {
  jclass c = e->FindClass("android/net/Uri");
  auto m = e->GetStaticMethodID(c, "encode", "(Ljava/lang/String;)Ljava/lang/String;");
  return str(e, e->CallStaticObjectMethod(c, m, text(e, s)));
}

void readReplaceFlag() {
  std::ifstream in(gDir / "config" / "dreams.json");
  const Json j = Json::parse(in, nullptr, false, true);
  if (j.is_object() && j.contains("replaceVanillaScreens") && j["replaceVanillaScreens"].is_boolean())
    gReplaceVanilla = j["replaceVanillaScreens"].get<bool>();
}

void command(JNIEnv *e, const std::string &c) {
  const size_t colon = c.find(':');
  const std::string verb = c.substr(0, colon), arg = colon == std::string::npos ? "" : c.substr(colon + 1);
  auto join = [&](const std::string &uri) {  // the page keeps animating, then sends "close"
    view(e, uri);
    gFlying = gTransitions.load();
    gSuppressed = true;
    if (!gFlying) hide(e);
  };
  auto vanilla = [&](const std::string &uri) {
    gSuppressed = true;
    if (!uri.empty()) view(e, uri);
    layout(e, true);
  };
  if (verb == "ready") {
    gReady = true;
    const auto [css, script] = gvidra::dlcMenu();
    if (!css.empty() || !script.empty())
      js(e, "dlc(" + Json(css).dump(-1, ' ', false, Json::error_handler_t::replace) + "," +
                Json(script).dump(-1, ' ', false, Json::error_handler_t::replace) + "," + gvidra::dlcStore() + ")");
    if (gShowing) openNow(e);
  } else if (verb == "close") {
    gSuppressed = true;
    hide(e);
  } else if (verb == "reopen") {
    openNow(e);
  } else if (verb == "play") {
    join("minecraft://?load=" + encode(e, arg.substr(0, arg.find('|'))));
  } else if (verb == "server") {
    const size_t at = arg.rfind(':');
    if (at != std::string::npos)
      join("minecraft://connect/?serverUrl=" + encode(e, arg.substr(0, at)) + "&serverPort=" + arg.substr(at + 1));
  } else if (verb == "new") {
    const auto id = createWorld(arg);
    if (id.empty()) js(e, "home();document.querySelector('#msg').textContent='Could not write the new world'");
    else join("minecraft://?load=" + id);
  } else if (verb == "add") {
    vanilla("minecraft://?addExternalServer=" + encode(e, arg));
  } else if (verb == "realm") {
    vanilla("minecraft://acceptRealmInvite?inviteID=" + encode(e, arg));
  } else if (c == "serverstab") {
    vanilla("minecraft://openServersTab");
  } else if (verb == "tap") {
    vanilla("");  // the player continues on the vanilla screen
  } else if (verb == "ping") {
    const size_t at = arg.rfind(':');
    if (at == std::string::npos) return;
    std::thread([arg, at] {
      const auto motd = pingServer(arg.substr(0, at), arg.substr(at + 1));
      std::lock_guard g(gReplyLock);
      gReply = "setInfo(" + Json(arg).dump() + "," + Json(motd).dump(-1, ' ', false, Json::error_handler_t::replace) + ")";
    }).detach();
  } else if (verb == "config") {
    std::ofstream(gDir / "config" / "dreams.json") << arg;
    readReplaceFlag();
  } else if (verb == "store") {
    gvidra::saveDlcStore(arg);
  } else {
    gvidra::logLine("menu %s", c.c_str());
  }
}

void tick(JNIEnv *e) {
  const int64_t now = gvidra::nowMs();
  const bool marker = gvidra::playScreenVisible();
  if (marker) gUnseen = 0;
  else if (!gUnseen) gUnseen = now;
  else if (now - gUnseen > 1500) gSuppressed = false;
  if (takeLeftWorld() && gTransitions && gEnabled) gWanted = true;
  if (inWorld() && !gFlying) {
    hide(e);
    return;
  }
  const bool orePlay = takeOrePlay() && gReplaceVanilla && !gSuppressed;
  const bool open = gWanted.exchange(false) || orePlay || (marker && gReplaceVanilla && !gSuppressed && (!gShowing || gMini));
  if (open && gEnabled) {
    if (!gDialog && !create(e)) return;
    gSuppressed = true;
    if (gReady) openNow(e);
    else show(e);
  }
  if (!gShowing) return;
  const auto title = str(e, get(e, gWeb, "getTitle", "()Ljava/lang/String;"));
  const size_t hash = title.rfind('#');
  if (hash != std::string::npos && title != gLast) {
    gLast = title;
    command(e, title.substr(0, hash));
  }
  std::string reply;
  {
    std::lock_guard g(gReplyLock);
    reply.swap(gReply);
  }
  if (!reply.empty()) js(e, reply);
}

int onTimer(int fd, int, void *) {
  uint64_t expirations;
  if (read(fd, &expirations, sizeof expirations) < 0) return 1;
  JNIEnv *e = nullptr;
  if (gVm->GetEnv(reinterpret_cast<void **>(&e), JNI_VERSION_1_6) != JNI_OK) return 1;
  if (e->PushLocalFrame(128) == 0) {
    tick(e);
    failed(e);
    e->PopLocalFrame(nullptr);
  }
  return 1;
}
}  // namespace

bool startMenu(JavaVM *vm, const fs::path &modDir) {
  gVm = vm;
  gDir = modDir;
  readReplaceFlag();
  gLooper = ALooper_forThread();
  if (!gLooper || gettid() != getpid()) {
    gvidra::logLine("Dreams Menu needs the main thread; menu not started");
    return false;
  }
  gTimer = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
  itimerspec every{{0, 100000000}, {1, 0}};
  timerfd_settime(gTimer, 0, &every, nullptr);
  return ALooper_addFd(gLooper, gTimer, ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, onTimer, nullptr) == 1;
}
void stopMenu() {
  if (gTimer < 0) return;
  ALooper_removeFd(gLooper, gTimer);
  close(gTimer);
  gTimer = -1;
  JNIEnv *e = nullptr;
  if (gVm->GetEnv(reinterpret_cast<void **>(&e), JNI_VERSION_1_6) == JNI_OK && gDialog) {
    call(e, gDialog, "dismiss", "()V");
    for (jobject *ref : {&gDialog, &gWeb, &gActivity}) {
      if (*ref) e->DeleteGlobalRef(*ref);
      *ref = nullptr;
    }
    gShowing = gReady = false;
  }
}
void requestOpen() { gWanted = true; }
void setMenuEnabled(bool on) { gEnabled = on; }
void setTransitions(bool on) { gTransitions = on; }
}  // namespace dreams
