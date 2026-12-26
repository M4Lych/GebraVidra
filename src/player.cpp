// Video: MediaExtractor -> MediaCodec -> ImageReader. Zero-copy GPU buffers
// when possible, CPU YUV conversion as fallback. Pictures use stb_image.
// Audio: a plain android.media.MediaPlayer on the same file.
#include "common.hpp"
#include "intro.hpp"

#include <fcntl.h>
#include <media/NdkImageReader.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>
#include <thread>
#include <random>
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace fs = std::filesystem;

namespace gvidra {
std::atomic<bool> gpuBroken{false};
namespace {

std::atomic<bool> gRun{false};
std::thread gThread;

void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

std::string lower(std::string v) {
  for (auto &c : v) c = char(tolower(static_cast<unsigned char>(c)));
  return v;
}
bool isPicture(const fs::path &p) {
  const auto e = lower(p.extension().string());
  return e == ".jpg" || e == ".jpeg" || e == ".png";
}

enum class Result { Next, Restart, Failed };

bool stillWanted(uint32_t revision) { return gRun && settings().revision == revision; }

Result showPicture(const fs::path &file, uint32_t revision, bool advance) {
  int w = 0, h = 0, n = 0;
  if (!stbi_info(file.c_str(), &w, &h, &n) || int64_t(w) * h > 40000000) return Result::Failed;
  stbi_uc *px = stbi_load(file.c_str(), &w, &h, &n, 4);
  if (!px) return Result::Failed;
  const int step = std::max(1, (std::max(w, h) + 2047) / 2048);
  const int ow = w / step, oh = h / step;
  std::vector<uint8_t> small(size_t(ow) * oh * 4);
  for (int y = 0; y < oh; ++y)
    for (int x = 0; x < ow; ++x)
      memcpy(&small[(size_t(y) * ow + x) * 4], px + (size_t(y) * step * w + x * step) * 4, 4);
  stbi_image_free(px);
  {
    Frame &f = frame();
    std::lock_guard g(f.lock);
    f.gpu = false;
    f.width = ow;
    f.height = oh;
    f.rotation = 0;
    f.rgba.swap(small);
    ++f.serial;
  }
  logLine("showing %s (%dx%d)", file.filename().c_str(), w, h);
  int64_t shownFor = 0, last = nowMs();
  while (stillWanted(revision)) {
    sleepMs(100);
    reloadConfigIfChanged();
    const int64_t now = nowMs();
    if (menuVisible()) shownFor += now - last;
    last = now;
    if (advance && shownFor >= std::max(2, settings().imageSeconds.load()) * 1000) return Result::Next;
  }
  return Result::Restart;
}

class Sound {
public:
  explicit Sound(JNIEnv *env) : env(env) {}
  ~Sound() { close(); }
  void update(const fs::path &file, bool want, float volume, float speed) {
    if (!env) return;
    if (!want) {
      if (player && playing) { call("pause"); playing = false; }
      return;
    }
    if (!player && !open(file)) return;
    if (volume != vol) {
      env->CallVoidMethod(player, id("setVolume", "(FF)V"), volume, volume);
      clear();
      vol = volume;
    }
    if (!playing) { call("start"); playing = true; rate = 1.0f; }
    if (speed != rate) { setSpeed(speed); rate = speed; }
  }
  // media position in ms, or -1 while silent
  int64_t position() {
    if (!player || !playing) return -1;
    const jint v = env->CallIntMethod(player, id("getCurrentPosition", "()I"));
    if (!clear()) return -1;
    if (v != lastPos) { lastPos = v; lastMove = nowMs(); }
    return nowMs() - lastMove > 300 ? -1 : v;  // a finished track is no clock
  }
  void seek(int64_t ms) {
    if (!player) return;
    env->CallVoidMethod(player, id("seekTo", "(I)V"), jint(ms));
    clear();
  }
  void rewind() {
    if (!player) return;
    env->CallVoidMethod(player, id("seekTo", "(I)V"), 0);
    clear();
    if (playing) call("start");
  }
  void close() {
    if (player) {
      call("release");
      env->DeleteGlobalRef(player);
      env->DeleteGlobalRef(cls);
      player = nullptr;
    }
    playing = false;
    vol = -1;
  }

private:
  JNIEnv *env;
  jobject player = nullptr;
  jclass cls = nullptr;
  bool playing = false, broken = false;
  float vol = -1, rate = 1;
  jint lastPos = -1;
  int64_t lastMove = 0;

  bool clear() {
    if (!env->ExceptionCheck()) return true;
    env->ExceptionClear();
    return false;
  }
  jmethodID id(const char *n, const char *s) { return env->GetMethodID(cls, n, s); }
  void call(const char *n) { env->CallVoidMethod(player, id(n, "()V")); clear(); }
  bool open(const fs::path &file) {
    if (broken) return false;
    jclass local = env->FindClass("android/media/MediaPlayer");
    if (!clear() || !local) return false;
    cls = static_cast<jclass>(env->NewGlobalRef(local));
    jobject obj = env->NewObject(cls, id("<init>", "()V"));
    player = env->NewGlobalRef(obj);
    jstring path = env->NewStringUTF(file.c_str());
    env->CallVoidMethod(player, id("setDataSource", "(Ljava/lang/String;)V"), path);
    bool ok = clear();
    if (ok) { env->CallVoidMethod(player, id("prepare", "()V")); ok = clear(); }
    env->DeleteLocalRef(path);
    env->DeleteLocalRef(obj);
    env->DeleteLocalRef(local);
    if (!ok) { close(); broken = true; logLine("audio unavailable for this file"); }
    return ok;
  }
  void setSpeed(float speed) {
    jobject p = env->CallObjectMethod(player,
                                      id("getPlaybackParams", "()Landroid/media/PlaybackParams;"));
    if (!clear() || !p) return;
    jclass pc = env->GetObjectClass(p);
    jobject same = env->CallObjectMethod(
        p, env->GetMethodID(pc, "setSpeed", "(F)Landroid/media/PlaybackParams;"), speed);
    if (clear())
      env->CallVoidMethod(player, id("setPlaybackParams", "(Landroid/media/PlaybackParams;)V"), p);
    clear();
    env->DeleteLocalRef(same);
    env->DeleteLocalRef(pc);
    env->DeleteLocalRef(p);
  }
};

struct Plane {
  uint8_t *data = nullptr;
  int len = 0, row = 0, pixel = 0;
};

// CPU fallback: YUV to RGBA, long side limited to 960 px, aspect kept.
void convert(AImage *image, std::vector<uint8_t> &out, int &ow, int &oh) {
  Plane pl[3];
  for (int i = 0; i < 3; ++i) {
    if (AImage_getPlaneData(image, i, &pl[i].data, &pl[i].len) != AMEDIA_OK) return;
    AImage_getPlaneRowStride(image, i, &pl[i].row);
    AImage_getPlanePixelStride(image, i, &pl[i].pixel);
  }
  AImageCropRect crop{};
  AImage_getCropRect(image, &crop);
  int w = crop.right - crop.left, h = crop.bottom - crop.top;
  if (w <= 0 || h <= 0) {
    crop = {};
    AImage_getWidth(image, &w);
    AImage_getHeight(image, &h);
  }
  const float scale = std::min(1.f, std::min(720, targetHeight() ? targetHeight() : 720) / float(std::min(w, h)));
  ow = std::max(2, int(w * scale));
  oh = std::max(2, int(h * scale));
  const bool hd = h >= 720;  // BT.709 for HD, BT.601 otherwise (limited range)
  const int rv = hd ? 459 : 409, gu = hd ? 55 : 100, gv = hd ? 136 : 208, bu = hd ? 541 : 516;
  auto clip = [](int v) { return uint8_t(std::clamp(v >> 8, 0, 255)); };
  out.resize(size_t(ow) * oh * 4);
  uint8_t *d = out.data();
  for (int y = 0; y < oh; ++y) {
    const int sy = crop.top + y * h / oh;
    for (int x = 0; x < ow; ++x, d += 4) {
      const int sx = crop.left + x * w / ow;
      const int yy = 298 * (pl[0].data[sy * pl[0].row + sx * pl[0].pixel] - 16) + 128;
      const int cu = pl[1].data[(sy / 2) * pl[1].row + (sx / 2) * pl[1].pixel] - 128;
      const int cv = pl[2].data[(sy / 2) * pl[2].row + (sx / 2) * pl[2].pixel] - 128;
      d[0] = clip(yy + rv * cv);
      d[1] = clip(yy - gu * cu - gv * cv);
      d[2] = clip(yy + bu * cu);
      d[3] = 255;
    }
  }
}

Result playVideo(const fs::path &file, uint32_t revision, bool advance, Sound &sound) {
  const int fd = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) return Result::Failed;
  struct stat st{};
  fstat(fd, &st);
  const bool gpu = !gpuBroken && !settings().cpuOnly;
  AMediaExtractor *ex = AMediaExtractor_new();
  AMediaCodec *codec = nullptr;
  AImageReader *reader = nullptr;
  bool ok = false;
  int rotation = 0, width = 0, height = 0;
  if (AMediaExtractor_setDataSourceFd(ex, fd, 0, st.st_size) == AMEDIA_OK) {
    for (size_t i = 0; i < AMediaExtractor_getTrackCount(ex) && !codec; ++i) {
      AMediaFormat *fmt = AMediaExtractor_getTrackFormat(ex, i);
      const char *mime = nullptr;
      if (AMediaFormat_getString(fmt, AMEDIAFORMAT_KEY_MIME, &mime) && !strncmp(mime, "video/", 6)) {
        AMediaFormat_getInt32(fmt, AMEDIAFORMAT_KEY_WIDTH, &width);
        AMediaFormat_getInt32(fmt, AMEDIAFORMAT_KEY_HEIGHT, &height);
        AMediaFormat_getInt32(fmt, "rotation-degrees", &rotation);
        AMediaFormat_setInt32(fmt, "rotation-degrees", 0);
        ANativeWindow *window = nullptr;
        media_status_t made = AMEDIA_ERROR_UNKNOWN;
        if (width > 0 && height > 0)
          made = gpu ? AImageReader_newWithUsage(width, height, AIMAGE_FORMAT_PRIVATE,
                                                 AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE, 5, &reader)
                     : AImageReader_new(width, height, AIMAGE_FORMAT_YUV_420_888, 3, &reader);
        if (made == AMEDIA_OK && AImageReader_getWindow(reader, &window) == AMEDIA_OK) {
          codec = AMediaCodec_createDecoderByType(mime);
          if (codec && AMediaCodec_configure(codec, fmt, window, nullptr, 0) == AMEDIA_OK &&
              AMediaCodec_start(codec) == AMEDIA_OK) {
            AMediaExtractor_selectTrack(ex, i);
            ok = true;
          }
        }
      }
      AMediaFormat_delete(fmt);
    }
  }
  if (ok) logLine("playing %s (%dx%d, %s)", file.filename().c_str(), width, height, gpu ? "GPU" : "CPU");
  else if (gpu) gpuBroken = true;
  std::vector<uint8_t> work;
  int64_t base = 0;
  float baseSpeed = 0;
  bool shown = false, finished = false;
  int failures = 0;
  int64_t lastShownPts = -1000, lastShownAt = 0, lastSeek = 0;
  int dropped = 0;
  while (ok && stillWanted(revision) && !(gpu && (gpuBroken || settings().cpuOnly))) {
    reloadConfigIfChanged();
    Settings &s = settings();
    const bool active = s.enabled && menuVisible();
    // one frame is always decoded up front so it is ready on first sight
    if (!active && shown) {
      sound.update(file, false, 0, 1);
      base = 0;
      sleepMs(50);
      continue;
    }
    const float speed = std::clamp(s.speed.load(), 0.25f, 2.0f);
    sound.update(file, active && (introActive() ? s.loadingSound.load() : s.sound.load()), s.volume / 100.0f, speed);

    ssize_t in = AMediaCodec_dequeueInputBuffer(codec, 1000);
    if (in >= 0) {
      size_t cap = 0;
      uint8_t *buf = AMediaCodec_getInputBuffer(codec, in, &cap);
      const ssize_t n = AMediaExtractor_readSampleData(ex, buf, cap);
      if (n < 0) {
        AMediaCodec_queueInputBuffer(codec, in, 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
      } else {
        AMediaCodec_queueInputBuffer(codec, in, 0, n, AMediaExtractor_getSampleTime(ex), 0);
        AMediaExtractor_advance(ex);
      }
    }
    AMediaCodecBufferInfo info{};
    const ssize_t out = AMediaCodec_dequeueOutputBuffer(codec, &info, 4000);
    if (out < 0) continue;
    const bool eos = info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM;
    bool picture = info.size > 0;
    if (picture) {
      const int64_t pts = info.presentationTimeUs / 1000;
      const int64_t due = int64_t(pts / speed);
      if (!base || speed != baseSpeed) { base = nowMs() - due; baseSpeed = speed; }
      // The sound is the clock when it plays; otherwise the wall clock is.
      int64_t late = nowMs() - (base + due);
      const int64_t audio = sound.position();
      if (audio >= 0) {
        if (std::llabs(audio - pts) < 1000) {
          late = int64_t((audio - pts) / speed);
          base = nowMs() - due - late;
        } else if (nowMs() - lastSeek > 2000) {
          sound.seek(pts);
          lastSeek = nowMs();
        }
      }
      if (late > 700) { base = nowMs() - due; late = 0; }  // long stall: resync
      if (late < 0) sleepMs(int(std::min<int64_t>(-late, 200)));
      // Skip instead of slowing down, and honour the frame rate limit.
      const bool behind = late > 70 && nowMs() - lastShownAt < 150;
      const int64_t gap = int64_t(1000 * speed / std::clamp(s.maxFps.load(), 15, 60));
      const bool tooSoon = shown && pts > lastShownPts && pts - lastShownPts < gap - 6;
      picture = !(shown && (behind || tooSoon));
      if (behind) ++dropped;
      if (picture) { lastShownPts = pts; lastShownAt = nowMs(); }
    }
    AMediaCodec_releaseOutputBuffer(codec, out, picture);
    if (picture) {
      AImage *image = nullptr;
      for (int i = 0; i < 50 && !image; ++i) {
        Frame &f = frame();
        std::lock_guard g(f.lock);
        // drop an unread frame first, so the reader never runs out of buffers
        if (gpu && f.pending) { AImage_delete(f.pending); f.pending = nullptr; }
        if (AImageReader_acquireLatestImage(reader, &image) == AMEDIA_OK) {
          if (gpu) {
            f.gpu = true;
            f.width = width;
            f.height = height;
            f.rotation = rotation;
            f.pending = image;
            ++f.serial;
          }
        } else {
          image = nullptr;
        }
        if (!image) sleepMs(1);
      }
      if (image) {
        if (!gpu) {
          int ow = 0, oh = 0;
          convert(image, work, ow, oh);
          AImage_delete(image);
          Frame &f = frame();
          std::lock_guard g(f.lock);
          f.gpu = false;
          f.width = ow;
          f.height = oh;
          f.rotation = rotation;
          f.rgba.swap(work);
          ++f.serial;
        }
        shown = true;
        failures = 0;
      } else if (++failures > 30) {
        logLine("decoder gives no readable frames");
        if (gpu) gpuBroken = true;
        ok = false;
      }
    }
    if (eos) {
      if (advance) { finished = true; break; }
      AMediaExtractor_seekTo(ex, 0, AMEDIAEXTRACTOR_SEEK_CLOSEST_SYNC);
      AMediaCodec_flush(codec);
      sound.rewind();
      base = 0;
      lastShownPts = -1000;
    }
  }
  if (dropped) logLine("skipped %d late frames; a lower resolution file plays smoother", dropped);
  sound.close();
  if (codec) { AMediaCodec_stop(codec); AMediaCodec_delete(codec); }
  if (reader) {
    Frame &f = frame();
    std::lock_guard g(f.lock);  // images die with their reader
    for (AImage **img : {&f.pending, &f.current, &f.previous}) {
      if (*img) AImage_delete(*img);
      *img = nullptr;
    }
    AImageReader_delete(reader);
  }
  AMediaExtractor_delete(ex);
  ::close(fd);
  if (finished) return Result::Next;
  if (ok || (gpu && gpuBroken)) return Result::Restart;
  return Result::Failed;
}

void run(JavaVM *vm) {
  JNIEnv *env = nullptr;
  if (vm && vm->AttachCurrentThread(&env, nullptr) != JNI_OK) env = nullptr;
  std::mt19937 rng{std::random_device{}()};
  size_t index = 0;
  fs::path current;
  while (gRun) {
    reloadConfigIfChanged();
    const uint32_t revision = settings().revision;
    if (introActive()) {
      const fs::path clip = introClip();
      if (clip.empty()) { endIntro("no video"); continue; }
      Sound sound(env);
      const Result r = playVideo(clip, revision, true, sound);
      if (r == Result::Failed) endIntro("could not play");
      if (r == Result::Next) {  // hold the last picture until the menu is ready
        introVideoFinished();
        while (gRun && introActive()) sleepMs(50);
      }
      continue;
    }
    const auto clips = playlist();
    if (clips.empty()) {
      for (int i = 0; i < 40 && stillWanted(revision); ++i) { sleepMs(50); reloadConfigIfChanged(); }
      continue;
    }
    const auto found = std::find(clips.begin(), clips.end(), current);
    index = found != clips.end() ? size_t(found - clips.begin()) : index % clips.size();
    current = clips[index];
    const bool advance = clips.size() > 1;
    Sound sound(env);
    const Result r = isPicture(current) ? showPicture(current, revision, advance)
                                        : playVideo(current, revision, advance, sound);
    if (r == Result::Failed) {
      logLine("could not open %s", current.filename().c_str());
      for (int i = 0; i < 40 && stillWanted(revision); ++i) sleepMs(50);
    }
    if (r == Result::Next || (r == Result::Failed && advance)) {
      index += settings().shuffle && clips.size() > 1 ? 1 + rng() % (clips.size() - 1) : 1;
      current = clips[index % clips.size()];
    }
  }
  if (env) vm->DetachCurrentThread();
}

}  // namespace

void startPlayer(JavaVM *vm) {
  if (gRun.exchange(true)) return;
  gThread = std::thread(run, vm);
}

void stopPlayer() {
  gRun = false;
  if (gThread.joinable()) gThread.join();
}

}  // namespace gvidra
