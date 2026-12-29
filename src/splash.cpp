#include "splash.hpp"
#include "common.hpp"
#include "overlay.hpp"
#include "stb_image.h"  // implementation is in player.cpp

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl31.h>
#include <GLES2/gl2ext.h>
#include <aaudio/AAudio.h>
#include <android/hardware_buffer.h>
#include <media/NdkImageReader.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaDataSource.h>
#include <media/NdkMediaExtractor.h>

#include <algorithm>
#include <cstring>
#include <thread>
#include <unistd.h>

// ---- the video, baked into the library ----------------------------------
// GVIDRA_SPLASH is the path to assets/splash.mp4, set in CMakeLists.txt.
__asm__(".pushsection .rodata\n"
        ".balign 16\n"
        ".global gv_splash_begin\n.hidden gv_splash_begin\n"
        ".global gv_splash_end\n.hidden gv_splash_end\n"
        "gv_splash_begin:\n"
        ".incbin \"" GVIDRA_SPLASH "\"\n"
        "gv_splash_end:\n"
        ".balign 16\n"
        ".global gv_still_begin\n.hidden gv_still_begin\n"
        ".global gv_still_end\n.hidden gv_still_end\n"
        "gv_still_begin:\n"
        ".incbin \"" GVIDRA_STILL "\"\n"
        "gv_still_end:\n"
        ".popsection\n");
extern "C" const unsigned char gv_splash_begin[], gv_splash_end[], gv_still_begin[], gv_still_end[];

namespace gvidra {
namespace {
// ---- settings you may want to change ------------------------------------
constexpr bool kSound = true;           // false = silent loading screen
constexpr int64_t kGiveUpMs = 5000;     // no video by then: show its last picture instead

std::atomic<bool> gQuit{false}, gFailed{false};
// Playback position in ms. It only moves while frames are being drawn, so a
// stall of the loading game pauses the video instead of skipping it.
std::atomic<int64_t> gClock{0};
std::atomic<bool> gStarted{false};  // the first picture is on screen
int64_t gLast = 0, gWaited = 0;     // GL thread
GLuint gStill = 0;
int gStillW = 0, gStillH = 0;
std::thread gVideo, gAudio;

// GL thread only
AImageReader *gReader = nullptr;
AImage *gImage = nullptr, *gPrevious = nullptr;
EGLImageKHR gEgl = EGL_NO_IMAGE_KHR;
GLuint gProgram = 0, gTexture = 0, gVao = 0;
float gCrop[4] = {0, 0, 1, 1};
int gVideoW = 0, gVideoH = 0;

// ---- reading the embedded bytes ------------------------------------------
size_t splashSize() { return size_t(gv_splash_end - gv_splash_begin); }
ssize_t readAt(void *, off64_t at, void *out, size_t n) {
  if (at < 0 || size_t(at) >= splashSize()) return -1;
  n = std::min(n, splashSize() - size_t(at));
  std::memcpy(out, gv_splash_begin + at, n);
  return ssize_t(n);
}
ssize_t totalSize(void *) { return ssize_t(splashSize()); }
void noClose(void *) {}

struct Track {
  AMediaDataSource *source = nullptr;
  AMediaExtractor *extractor = nullptr;
  AMediaCodec *codec = nullptr;
  AMediaFormat *format = nullptr;
  bool started = false;
  ~Track() {
    if (started) AMediaCodec_stop(codec);
    if (codec) AMediaCodec_delete(codec);
    if (format) AMediaFormat_delete(format);
    if (extractor) AMediaExtractor_delete(extractor);
    if (source) AMediaDataSource_delete(source);
  }
  bool open(const char *kind, ANativeWindow *window) {
    source = AMediaDataSource_new();
    AMediaDataSource_setReadAt(source, readAt);
    AMediaDataSource_setGetSize(source, totalSize);
    AMediaDataSource_setClose(source, noClose);
    extractor = AMediaExtractor_new();
    if (AMediaExtractor_setDataSourceCustom(extractor, source) != AMEDIA_OK) return false;
    for (size_t i = 0; i < AMediaExtractor_getTrackCount(extractor); ++i) {
      AMediaFormat *f = AMediaExtractor_getTrackFormat(extractor, i);
      const char *mime = nullptr;
      if (AMediaFormat_getString(f, AMEDIAFORMAT_KEY_MIME, &mime) && !strncmp(mime, kind, strlen(kind))) {
        format = f;
        codec = AMediaCodec_createDecoderByType(mime);
        if (!codec || AMediaCodec_configure(codec, format, window, nullptr, 0) != AMEDIA_OK ||
            AMediaCodec_start(codec) != AMEDIA_OK)
          return false;
        started = true;
        AMediaExtractor_selectTrack(extractor, i);
        return true;
      }
      AMediaFormat_delete(f);
    }
    return false;
  }
  void feed(bool &inputDone) {
    if (inputDone) return;
    const ssize_t in = AMediaCodec_dequeueInputBuffer(codec, 2000);
    if (in < 0) return;
    size_t cap = 0;
    uint8_t *buf = AMediaCodec_getInputBuffer(codec, in, &cap);
    const ssize_t n = AMediaExtractor_readSampleData(extractor, buf, cap);
    if (n < 0) {
      inputDone = true;
      AMediaCodec_queueInputBuffer(codec, in, 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
    } else {
      AMediaCodec_queueInputBuffer(codec, in, 0, n, AMediaExtractor_getSampleTime(extractor), 0);
      AMediaExtractor_advance(extractor);
    }
  }
};

// Plays once; the last picture stays on screen.
void videoThread(ANativeWindow *window) {
  Track t;
  if (!t.open("video/", window)) {
    gFailed = true;
    logLine("splash: video decoder unavailable");
    return;
  }
  bool inputDone = false, shownFirst = false;
  while (!gQuit) {
    t.feed(inputDone);
    AMediaCodecBufferInfo info{};
    const ssize_t out = AMediaCodec_dequeueOutputBuffer(t.codec, &info, 4000);
    if (out < 0) continue;
    // the first picture goes out at once, the rest wait for their time
    while (shownFirst && !gQuit &&
           (!gStarted || gClock < info.presentationTimeUs / 1000))
      usleep(3000);
    const bool picture = info.size > 0;
    AMediaCodec_releaseOutputBuffer(t.codec, out, picture && !gQuit);
    shownFirst = shownFirst || picture;
    if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) break;
  }
}

void audioThread() {
  Track t;
  if (!t.open("audio/", nullptr)) return;
  int32_t rate = 48000, channels = 2;
  AMediaFormat_getInt32(t.format, AMEDIAFORMAT_KEY_SAMPLE_RATE, &rate);
  AMediaFormat_getInt32(t.format, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &channels);

  std::vector<int16_t> pcm;  // the whole (short) sound, decoded up front
  bool inputDone = false;
  const int64_t limit = nowMs() + 4000;
  while (!gQuit && nowMs() < limit) {
    t.feed(inputDone);
    AMediaCodecBufferInfo info{};
    const ssize_t out = AMediaCodec_dequeueOutputBuffer(t.codec, &info, 4000);
    if (out == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
      AMediaFormat *f = AMediaCodec_getOutputFormat(t.codec);
      AMediaFormat_getInt32(f, AMEDIAFORMAT_KEY_SAMPLE_RATE, &rate);
      AMediaFormat_getInt32(f, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &channels);
      AMediaFormat_delete(f);
    }
    if (out < 0) continue;
    size_t cap = 0;
    if (const uint8_t *buf = AMediaCodec_getOutputBuffer(t.codec, out, &cap)) {
      const auto *s = reinterpret_cast<const int16_t *>(buf + info.offset);
      pcm.insert(pcm.end(), s, s + info.size / 2);
    }
    AMediaCodec_releaseOutputBuffer(t.codec, out, false);
    if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) break;
  }
  while (!gQuit && !gFailed && !gStarted) usleep(3000);
  if (gQuit || gFailed || pcm.empty() || channels <= 0) return;

  AAudioStreamBuilder *builder = nullptr;
  AAudioStream *stream = nullptr;
  if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) return;
  AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
  AAudioStreamBuilder_setChannelCount(builder, channels);
  AAudioStreamBuilder_setSampleRate(builder, rate);
  AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);
  if (AAudioStreamBuilder_openStream(builder, &stream) == AAUDIO_OK) {
    AAudioStream_requestStart(stream);
    const size_t frames = pcm.size() / channels;
    size_t done = 0;
    while (!gQuit && !gFailed && done < frames) {
      // stay with the picture: never more than a quarter second ahead
      if (int64_t(done) * 1000 / rate > gClock + 250) { usleep(5000); continue; }
      const auto n = AAudioStream_write(stream, pcm.data() + done * channels,
                                        int32_t(std::min<size_t>(960, frames - done)), 100000000);
      if (n < 0) break;
      done += size_t(n);
    }
    if (!gQuit) usleep(200000);  // let the buffer drain
    AAudioStream_requestStop(stream);
    AAudioStream_close(stream);
  }
  AAudioStreamBuilder_delete(builder);
}

GLuint build() {
  const char *src[2] = {
      "#version 300 es\n"
      "out vec2 vP;void main(){"
      "vP=vec2(float((gl_VertexID&1)*2-1),float((gl_VertexID&2)-1));"
      "gl_Position=vec4(vP,0.0,1.0);}",
      // the whole video is visible; the leftover screen repeats its edge colour
      "#version 300 es\n"
      "#extension GL_OES_EGL_image_external_essl3 : require\n"
      "precision mediump float;"
      "uniform samplerExternalOES uTex;uniform highp vec2 uScale;uniform highp vec4 uCrop;"
      "in vec2 vP;out vec4 c;void main(){"
      "highp vec2 u=clamp(vec2(vP.x*uScale.x,-vP.y*uScale.y)*0.5+0.5,0.002,0.998);"
      "c=vec4(texture(uTex,uCrop.xy+u*uCrop.zw).rgb,1.0);}"};
  const GLuint program = glCreateProgram();
  for (int i = 0; i < 2; ++i) {
    const GLuint s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
    glShaderSource(s, 1, &src[i], nullptr);
    glCompileShader(s);
    glAttachShader(program, s);
    glDeleteShader(s);
  }
  glLinkProgram(program);
  GLint ok = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &ok);
  if (ok) return program;
  glDeleteProgram(program);
  return 0;
}

// Puts the newest decoded picture into the external texture (no copy).
void takeFrame() {
  static auto client = reinterpret_cast<PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC>(
      eglGetProcAddress("eglGetNativeClientBufferANDROID"));
  static auto create = reinterpret_cast<PFNEGLCREATEIMAGEKHRPROC>(eglGetProcAddress("eglCreateImageKHR"));
  static auto destroy = reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(eglGetProcAddress("eglDestroyImageKHR"));
  static auto target = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(
      eglGetProcAddress("glEGLImageTargetTexture2DOES"));
  AImage *next = nullptr;
  if (!gReader || !client || !create || !destroy || !target ||
      AImageReader_acquireLatestImage(gReader, &next) != AMEDIA_OK || !next)
    return;
  AHardwareBuffer *buffer = nullptr;
  EGLImageKHR egl = EGL_NO_IMAGE_KHR;
  const EGLint attrs[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
  if (AImage_getHardwareBuffer(next, &buffer) == AMEDIA_OK)
    egl = create(eglGetCurrentDisplay(), EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, client(buffer), attrs);
  if (egl == EGL_NO_IMAGE_KHR) {
    AImage_delete(next);
    return;
  }
  if (!gTexture) glGenTextures(1, &gTexture);
  glBindTexture(GL_TEXTURE_EXTERNAL_OES, gTexture);
  glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  target(GL_TEXTURE_EXTERNAL_OES, egl);
  if (gEgl != EGL_NO_IMAGE_KHR) destroy(eglGetCurrentDisplay(), gEgl);
  gEgl = egl;

  AHardwareBuffer_Desc desc{};
  AHardwareBuffer_describe(buffer, &desc);
  AImageCropRect r{};
  AImage_getCropRect(next, &r);
  if (r.right <= r.left || r.bottom <= r.top) r = {0, 0, int32_t(desc.width), int32_t(desc.height)};
  gVideoW = r.right - r.left;
  gVideoH = r.bottom - r.top;
  gCrop[0] = float(r.left) / desc.width;
  gCrop[1] = float(r.top) / desc.height;
  gCrop[2] = float(gVideoW) / desc.width;
  gCrop[3] = float(gVideoH) / desc.height;

  if (gPrevious) AImage_delete(gPrevious);  // the GPU may still read the last one
  gPrevious = gImage;
  gImage = next;
}
}  // namespace

void startSplash() {
  gQuit = false;
  gFailed = false;
  gStarted = false;
  gClock = 0;
  gLast = gWaited = 0;
  ANativeWindow *window = nullptr;
  // same size as the video, so it is never scaled down while decoding
  if (AImageReader_newWithUsage(2560, 1440, AIMAGE_FORMAT_PRIVATE,
                                AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE, 5, &gReader) != AMEDIA_OK ||
      AImageReader_getWindow(gReader, &window) != AMEDIA_OK) {
    gFailed = true;
    return;
  }
  gVideo = std::thread(videoThread, window);
  if (kSound) gAudio = std::thread(audioThread);
}

void playSplash() {
  const int64_t now = nowMs();
  const int64_t step = gLast ? std::min<int64_t>(now - gLast, 100) : 0;
  gLast = now;
  if (gStarted || gFailed) {
    gClock += step;
  } else if ((gWaited += step) > kGiveUpMs) {
    gFailed = true;
    logLine("splash: no video picture, showing the still image");
  }
}

int64_t splashTime() { return gClock; }
bool splashFailed() { return gFailed; }

void drawStill(int width, int height) {
  if (!gStill) {
    int channels = 0;
    stbi_uc *pixels = stbi_load_from_memory(gv_still_begin, int(gv_still_end - gv_still_begin),
                                            &gStillW, &gStillH, &channels, 4);
    if (!pixels) return;
    GLint texture = 0, unpack = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glGenTextures(1, &gStill);
    glBindTexture(GL_TEXTURE_2D, gStill);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, gStillW, gStillH, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, GLuint(texture));
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(unpack));
    stbi_image_free(pixels);
  }
  const float k = std::min(float(width) / gStillW, float(height) / gStillH);
  const float w = gStillW * k, h = gStillH * k;
  drawImage(gStill, (width - w) / 2, (height - h) / 2, w, h, width, height);
}

bool drawSplash(int width, int height, float holeX, float holeY) {
  if (gFailed || width <= 0 || height <= 0) return false;
  GLint program, vao, active, texture, sampler, fbo, vp[4], box[4];
  GLboolean mask[4];
  const GLenum caps[] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST};
  GLboolean on[5];
  glGetIntegerv(GL_CURRENT_PROGRAM, &program);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
  glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
  glActiveTexture(GL_TEXTURE0);
  glGetIntegerv(GL_TEXTURE_BINDING_EXTERNAL_OES, &texture);
  glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
  glGetIntegerv(GL_VIEWPORT, vp);
  glGetIntegerv(GL_SCISSOR_BOX, box);
  glGetBooleanv(GL_COLOR_WRITEMASK, mask);
  for (int i = 0; i < 5; ++i) { on[i] = glIsEnabled(caps[i]); glDisable(caps[i]); }

  takeFrame();
  if (gImage) gStarted = true;
  if (!gProgram) {
    gProgram = build();
    glGenVertexArrays(1, &gVao);
    if (!gProgram) gFailed = true;
  }
  const bool ready = gProgram && gImage;
  if (ready) {
    const float video = float(gVideoW) / gVideoH, screen = float(width) / height;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(gProgram);
    glUniform2f(glGetUniformLocation(gProgram, "uScale"), std::max(1.f, screen / video),
                std::max(1.f, video / screen));
    glUniform4fv(glGetUniformLocation(gProgram, "uCrop"), 1, gCrop);
    glBindSampler(0, 0);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, gTexture);
    glBindVertexArray(gVao);
    const int hx = int(holeX), hy = int(holeY);
    if (hx <= 0 || hy <= 0) {
      glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    } else {  // four strips around the opening window
      const int l = std::max(0, width / 2 - hx), r = std::min(width, width / 2 + hx);
      const int b = std::max(0, height / 2 - hy), t = std::min(height, height / 2 + hy);
      const int parts[4][4] = {{0, 0, width, b}, {0, t, width, height - t},
                               {0, b, l, t - b}, {r, b, width - r, t - b}};
      glEnable(GL_SCISSOR_TEST);
      for (const auto &p : parts) {
        glScissor(p[0], p[1], p[2], p[3]);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
      }
      glDisable(GL_SCISSOR_TEST);
    }
  }

  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(fbo));
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  glScissor(box[0], box[1], box[2], box[3]);
  glBindVertexArray(vao);
  glUseProgram(program);
  glBindTexture(GL_TEXTURE_EXTERNAL_OES, texture);
  glBindSampler(0, sampler);
  glActiveTexture(active);
  glColorMask(mask[0], mask[1], mask[2], mask[3]);
  for (int i = 0; i < 5; ++i)
    if (on[i]) glEnable(caps[i]);
  return ready;
}

void stopSplash() {
  gQuit = true;
  if (gVideo.joinable()) gVideo.join();
  if (gAudio.joinable()) gAudio.join();
  if (gEgl != EGL_NO_IMAGE_KHR) {
    if (auto destroy = reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(eglGetProcAddress("eglDestroyImageKHR")))
      destroy(eglGetCurrentDisplay(), gEgl);
  }
  gEgl = EGL_NO_IMAGE_KHR;
  if (gImage) AImage_delete(gImage);
  if (gPrevious) AImage_delete(gPrevious);
  gImage = gPrevious = nullptr;
  if (gReader) AImageReader_delete(gReader);
  gReader = nullptr;
  if (gTexture) glDeleteTextures(1, &gTexture);
  if (gProgram) glDeleteProgram(gProgram);
  if (gVao) glDeleteVertexArrays(1, &gVao);
  if (gStill) glDeleteTextures(1, &gStill);
  gTexture = gProgram = gVao = gStill = 0;
}

void resetSplash() {
  gProgram = gTexture = gVao = gStill = 0;
  gEgl = EGL_NO_IMAGE_KHR;
}
}  // namespace gvidra
