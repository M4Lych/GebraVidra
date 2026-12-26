// Recognises the menu panorama among the game's draw calls, skips it and
// paints the current video frame in its place. No resource pack is needed.
#include "common.hpp"
#include "intro.hpp"
#include "pausepanel.hpp"
#include "platform.hpp"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <android/hardware_buffer.h>
#include <GLES3/gl31.h>
#include <GLES2/gl2ext.h>
#include <dlfcn.h>
#include <pl/memory/Hook.hpp>

#include <algorithm>
#include <map>
#include <string>

namespace gvidra {
namespace {

thread_local bool tInside = false;
std::atomic<int64_t> gLastSeen{0}, gPanorama{0};  // gPanorama: menu on screen

// ---- render-thread state ------------------------------------------------
struct Sampler { GLint unit; bool cube; };
std::map<GLuint, std::vector<Sampler>> gPrograms;
struct Face { GLuint tex = 0; int size = 0; bool cube = false; };
std::vector<GLuint> gRun, gFaces;
GLuint gRunProgram = 0, gFaceProgram = 0;
long gFrame = 0, gPainted = -1;
int gDraws = 0, gLastDraws = 0, gDumpLeft = 0;
bool gRecognised = false;
EGLContext gContext = EGL_NO_CONTEXT;
GLuint gProg[2] = {0, 0}, gTex[2] = {0, 0}, gVao = 0;  // [0] RGBA, [1] external
EGLImageKHR gImage = EGL_NO_IMAGE_KHR;
uint64_t gSerial = 0;
int gKind = -1, gW = 0, gH = 0, gRot = 0, gTexW = 0, gTexH = 0;
float gCrop[4] = {0, 0, 1, 1};
bool gPaintOk = false;
bool gOverlay = false;  // drawing the loading video
std::atomic<int64_t> gLastSwap{0};
GLuint gFbo = 0, gScaled = 0;
int gScaledW = 0, gScaledH = 0, gResolution = -1;
long gLastMatch = 0;

const std::vector<Sampler> &samplers(GLuint program) {
  auto it = gPrograms.find(program);
  if (it != gPrograms.end()) return it->second;
  auto &list = gPrograms[program];
  GLint count = 0;
  glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &count);
  for (GLint i = 0; i < count && list.size() < 4; ++i) {
    char name[96];
    GLint size = 0;
    GLenum type = 0;
    glGetActiveUniform(program, i, sizeof name, nullptr, &size, &type, name);
    if (type != GL_SAMPLER_2D && type != GL_SAMPLER_CUBE) continue;
    const GLint loc = glGetUniformLocation(program, name);
    GLint unit = 0;
    if (loc >= 0) glGetUniformiv(program, loc, &unit);
    list.push_back({unit, type == GL_SAMPLER_CUBE});
  }
  return list;
}

// First large square texture the program samples, or nothing.
Face faceOf(GLuint program) {
  Face face;
  GLint active = 0;
  glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
  for (const Sampler &s : samplers(program)) {
    glActiveTexture(GL_TEXTURE0 + s.unit);
    GLint tex = 0, w = 0, h = 0;
    glGetIntegerv(s.cube ? GL_TEXTURE_BINDING_CUBE_MAP : GL_TEXTURE_BINDING_2D, &tex);
    if (tex) {
      const GLenum t = s.cube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X : GL_TEXTURE_2D;
      glGetTexLevelParameteriv(t, 0, GL_TEXTURE_WIDTH, &w);
      glGetTexLevelParameteriv(t, 0, GL_TEXTURE_HEIGHT, &h);
    }
    if (gDumpLeft > 0)
      logLine("  program %u unit %d cube=%d tex %d %dx%d", program, s.unit, s.cube, tex, w, h);
    if (w == h && w >= 256) { face = {GLuint(tex), w, s.cube}; break; }
  }
  glActiveTexture(GLenum(active));
  return face;
}

GLuint buildProgram(bool external) {
  const char *vs = "#version 300 es\nout vec2 vP;void main(){"
                   "vP=vec2(float((gl_VertexID&1)*2-1),float((gl_VertexID&2)-1));"
                   "gl_Position=vec4(vP,0.0,1.0);}";
  std::string fs = "#version 300 es\n";
  if (external) fs += "#extension GL_OES_EGL_image_external_essl3 : require\n";
  fs += "precision mediump float;\n";
  fs += external ? "uniform samplerExternalOES uTex;\n" : "uniform sampler2D uTex;\n";
  fs += "uniform highp vec4 uPlace,uCrop;uniform float uLight;uniform int uRot;\n"
        "in vec2 vP;out vec4 c;void main(){highp vec2 q=(vP-uPlace.zw)/uPlace.xy;"
        "highp vec2 u=vec2(q.x,-q.y)*0.5+0.5;"
        "if(u.x<0.0||u.x>1.0||u.y<0.0||u.y>1.0){c=vec4(0.0,0.0,0.0,1.0);return;}"
        "if(uRot==90)u=vec2(u.y,1.0-u.x);else if(uRot==180)u=1.0-u;"
        "else if(uRot==270)u=vec2(1.0-u.y,u.x);"
        "c=vec4(texture(uTex,uCrop.xy+u*uCrop.zw).rgb*uLight,1.0);}";
  const char *sources[2] = {vs, fs.c_str()};
  GLuint program = glCreateProgram();
  for (int i = 0; i < 2; ++i) {
    GLuint sh = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
    glShaderSource(sh, 1, &sources[i], nullptr);
    glCompileShader(sh);
    glAttachShader(program, sh);
    glDeleteShader(sh);
  }
  glLinkProgram(program);
  GLint ok = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &ok);
  if (!ok) { glDeleteProgram(program); logLine("shader %d link failed", external); return 0; }
  return program;
}

void newTexture(int kind, GLenum target) {
  if (!gTex[kind]) {
    glGenTextures(1, &gTex[kind]);
    glBindTexture(target, gTex[kind]);
    glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }
  glBindTexture(target, gTex[kind]);
}

// Zero-copy: wrap the decoder's hardware buffer in an external texture.
bool importImage(AImage *image) {
  static auto client = reinterpret_cast<PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC>(
      eglGetProcAddress("eglGetNativeClientBufferANDROID"));
  static auto create = reinterpret_cast<PFNEGLCREATEIMAGEKHRPROC>(eglGetProcAddress("eglCreateImageKHR"));
  static auto destroy = reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(eglGetProcAddress("eglDestroyImageKHR"));
  static auto target = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(
      eglGetProcAddress("glEGLImageTargetTexture2DOES"));
  AHardwareBuffer *buffer = nullptr;
  if (!client || !create || !destroy || !target ||
      AImage_getHardwareBuffer(image, &buffer) != AMEDIA_OK)
    return false;
  const EGLint attrs[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
  EGLImageKHR next = create(eglGetCurrentDisplay(), EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID,
                            client(buffer), attrs);
  if (next == EGL_NO_IMAGE_KHR) return false;
  newTexture(1, GL_TEXTURE_EXTERNAL_OES);
  while (glGetError() != GL_NO_ERROR) {}
  target(GL_TEXTURE_EXTERNAL_OES, next);
  if (glGetError() != GL_NO_ERROR) { destroy(eglGetCurrentDisplay(), next); return false; }
  if (gImage != EGL_NO_IMAGE_KHR) destroy(eglGetCurrentDisplay(), gImage);
  gImage = next;
  AHardwareBuffer_Desc desc{};
  AHardwareBuffer_describe(buffer, &desc);
  AImageCropRect r{};
  AImage_getCropRect(image, &r);
  if (r.right <= r.left || r.bottom <= r.top) r = {0, 0, int(desc.width), int(desc.height)};
  gCrop[0] = float(r.left) / desc.width;
  gCrop[1] = float(r.top) / desc.height;
  gCrop[2] = float(r.right - r.left) / desc.width;
  gCrop[3] = float(r.bottom - r.top) / desc.height;
  return true;
}

// Shrinks a new frame once, so every menu frame samples the smaller copy.
void downscale() {
  gResolution = settings().resolution;
  const int limit = targetHeight();
  const int shorter = std::min(gW, gH);
  if (!limit || shorter <= limit || !gProg[gKind]) return;
  const int w = gW * limit / shorter, h = gH * limit / shorter;
  if (!gFbo) glGenFramebuffers(1, &gFbo);
  if (w != gScaledW || h != gScaledH) {
    if (gScaled) glDeleteTextures(1, &gScaled);
    glGenTextures(1, &gScaled);
    glBindTexture(GL_TEXTURE_2D, gScaled);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gScaledW = w;
    gScaledH = h;
  }
  GLint oldDraw = 0, vp[4];
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &oldDraw);
  glGetIntegerv(GL_VIEWPORT, vp);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, gFbo);
  glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gScaled, 0);
  if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
    const GLuint p = gProg[gKind];
    glViewport(0, 0, w, h);
    glUseProgram(p);
    glUniform4f(glGetUniformLocation(p, "uPlace"), 1, 1, 0, 0);
    glUniform4fv(glGetUniformLocation(p, "uCrop"), 1, gCrop);
    glUniform1f(glGetUniformLocation(p, "uLight"), 1);
    glUniform1i(glGetUniformLocation(p, "uRot"), 0);
    glBindTexture(gKind ? GL_TEXTURE_EXTERNAL_OES : GL_TEXTURE_2D, gTex[gKind]);
    glBindVertexArray(gVao);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    gKind = 2;  // the framebuffer copy, stored bottom-up
    gCrop[0] = 0; gCrop[1] = 1; gCrop[2] = 1; gCrop[3] = -1;
  }
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(oldDraw));
  glViewport(vp[0], vp[1], vp[2], vp[3]);
}

// Takes over whatever the decoder produced since the last call.
void consume() {
  Frame &f = frame();
  std::lock_guard g(f.lock);
  if (f.serial == gSerial) return;
  if (f.gpu) {
    if (!f.pending || !gProg[1]) return;
    if (f.previous) AImage_delete(f.previous);
    f.previous = f.current;
    f.current = f.pending;
    f.pending = nullptr;
    if (!importImage(f.current)) { gpuBroken = true; logLine("GPU path failed, using CPU"); return; }
    gKind = 1;
  } else {
    if (f.rgba.size() != size_t(f.width) * f.height * 4 || f.rgba.empty()) return;
    newTexture(0, GL_TEXTURE_2D);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    if (gTexW != f.width || gTexH != f.height) {
      gTexW = f.width;
      gTexH = f.height;
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, gTexW, gTexH, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                   f.rgba.data());
    } else {
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gTexW, gTexH, GL_RGBA, GL_UNSIGNED_BYTE,
                      f.rgba.data());
    }
    gCrop[0] = gCrop[1] = 0;
    gCrop[2] = gCrop[3] = 1;
    gKind = 0;
  }
  if (gW != f.width || gH != f.height)
    logLine("drawing %dx%d (%s)", f.width, f.height, f.gpu ? "GPU" : "CPU");
  gW = f.width;
  gH = f.height;
  gRot = f.rotation;
  gSerial = f.serial;
  downscale();
}

bool paint() {
  GLint prog, vao, active, tex2d, texExt, sampler, pbo, align, row, skipR, skipP, vp[4];
  GLboolean mask[4];
  const GLenum caps[] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST};
  GLboolean on[5];
  glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
  glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
  glActiveTexture(GL_TEXTURE0);
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex2d);
  glGetIntegerv(GL_TEXTURE_BINDING_EXTERNAL_OES, &texExt);
  glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
  glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
  glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
  glGetIntegerv(GL_UNPACK_ROW_LENGTH, &row);
  glGetIntegerv(GL_UNPACK_SKIP_ROWS, &skipR);
  glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &skipP);
  glGetIntegerv(GL_VIEWPORT, vp);
  glGetBooleanv(GL_COLOR_WRITEMASK, mask);
  for (int i = 0; i < 5; ++i) { on[i] = glIsEnabled(caps[i]); glDisable(caps[i]); }

  if (!gVao) {
    glGenVertexArrays(1, &gVao);
    gProg[0] = buildProgram(false);
    gProg[1] = buildProgram(true);
    if (!gProg[1]) gpuBroken = true;
  }
  glBindSampler(0, 0);
  consume();
  const int shader = gKind == 1 ? 1 : 0;
  const bool ready = gKind >= 0 && gProg[shader] && gW > 0 && gH > 0 && vp[2] > 0 && vp[3] > 0;
  if (ready) {
    Settings &s = settings();
    const bool turned = gRot == 90 || gRot == 270;
    const float video = turned ? float(gH) / gW : float(gW) / gH;
    const float screen = float(vp[2]) / vp[3];
    float sx = 1, sy = 1;
    const bool wider = video > screen;
    const int fit = gOverlay ? int(kFill) : s.fit.load();
    if (fit == kFill) (wider ? sx : sy) = wider ? video / screen : screen / video;
    if (fit == kFit) (wider ? sy : sx) = wider ? screen / video : video / screen;
    const float zoom = gOverlay ? 1.f : std::clamp(s.zoom.load(), 50, 200) / 100.f;
    const GLuint p = gProg[shader];
    glUseProgram(p);  // uTex stays at unit 0
    glUniform4f(glGetUniformLocation(p, "uPlace"), sx * zoom * (!gOverlay && s.flip ? -1 : 1), sy * zoom * (gOverlay ? 1.f : std::clamp(s.height.load(), 50, 150) / 100.f),
                gOverlay ? 0.f : std::clamp(s.moveX.load(), -100, 100) / 100.f,
                gOverlay ? 0.f : std::clamp(s.moveY.load(), -100, 100) / 100.f);
    glUniform4fv(glGetUniformLocation(p, "uCrop"), 1, gCrop);
    glUniform1f(glGetUniformLocation(p, "uLight"), gOverlay ? 1.f : 1.f - std::clamp(s.dim.load(), 0, 80) / 100.f);
    glUniform1i(glGetUniformLocation(p, "uRot"), gRot);
    glBindTexture(shader ? GL_TEXTURE_EXTERNAL_OES : GL_TEXTURE_2D, gKind == 2 ? gScaled : gTex[shader]);
    glBindVertexArray(gVao);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }

  glBindVertexArray(vao);
  glUseProgram(prog);
  glBindTexture(GL_TEXTURE_2D, tex2d);
  glBindTexture(GL_TEXTURE_EXTERNAL_OES, texExt);
  glBindSampler(0, sampler);
  glActiveTexture(active);
  glBindBuffer(GL_PIXEL_UNPACK_BUFFER, pbo);
  glPixelStorei(GL_UNPACK_ALIGNMENT, align);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, row);
  glPixelStorei(GL_UNPACK_SKIP_ROWS, skipR);
  glPixelStorei(GL_UNPACK_SKIP_PIXELS, skipP);
  glColorMask(mask[0], mask[1], mask[2], mask[3]);
  for (int i = 0; i < 5; ++i)
    if (on[i]) glEnable(caps[i]);
  return ready;
}

// ---- distance fog --------------------------------------------------------
// The game hands fog start/end to its shaders in these uniforms. Pushing them
// far out removes the fog at the edge of the world. Underwater and lava fog
// start close to zero and are left alone.
thread_local GLuint tProgram = 0;
std::map<GLuint, std::vector<GLint>> gFogSlots;
int gFogReported = 0;

const std::vector<GLint> &fogSlots(GLuint program) {
  auto it = gFogSlots.find(program);
  if (it != gFogSlots.end()) return it->second;
  auto &slots = gFogSlots[program];
  for (const char *name : {"FogAndDistanceControl", "FogControl"}) {
    const GLint at = glGetUniformLocation(program, name);
    if (at >= 0) {
      slots.push_back(at);
      if (gFogReported < 6) { ++gFogReported; logLine("fog control found: %s (program %u)", name, program); }
    }
  }
  return slots;
}

bool hasFrame() {
  std::lock_guard g(frame().lock);
  return frame().serial != 0;
}

// True when the draw belongs to the panorama and has been replaced.
bool intercept(GLsizei count) {
  ++gDraws;
  if (gDumpLeft > 0) { --gDumpLeft; logLine("draw #%d count %d", gDraws, int(count)); }
  // inside a world: stay completely out of the way
  if (gRecognised && gLastDraws > 600) return false;
  if (count > 36) { gRun.clear(); return false; }
  GLint program = 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &program);
  if (!program) return false;
  // once learned, only the panorama's own shader needs a closer look
  if (gRecognised && GLuint(program) != gFaceProgram && gFrame - gLastMatch < 180) return false;
  const Face face = faceOf(GLuint(program));
  if (!face.tex) { gRun.clear(); return false; }

  const bool known = GLuint(program) == gFaceProgram &&
                     std::find(gFaces.begin(), gFaces.end(), face.tex) != gFaces.end();
  if (!known) {
    if (face.cube) {
      gFaces = {face.tex};
      gFaceProgram = program;
    } else {
      if (GLuint(program) != gRunProgram) { gRun.clear(); gRunProgram = program; }
      if (std::find(gRun.begin(), gRun.end(), face.tex) == gRun.end()) gRun.push_back(face.tex);
      if (gRun.size() < 6) return false;
      gFaces = gRun;
      gFaceProgram = program;
      gRun.clear();
    }
    logLine("panorama recognised (program %d, %d px, cube=%d)", program, face.size, face.cube);
    gRecognised = true;
    return false;  // replacement starts with the next frame
  }
  gLastMatch = gFrame;
  gPanorama = nowMs();
  markHealthy();
  // Menus issue few draws; a busy previous frame means we are in a world.
  if (!settings().enabled || gLastDraws > 600 || !hasFrame()) return false;
  if (introActive()) return false;
  gLastSeen = nowMs();
  if (gPainted != gFrame) { gPaintOk = paint(); gPainted = gFrame; }
  return gPaintOk;
}

// Every library that exports a symbol gets its own detour and trampoline.
template <int N> struct Hooks {
  static inline decltype(&glUseProgram) use = nullptr;
  static inline decltype(&glUniform4fv) vec4v = nullptr;
  static void u(GLuint program) {
    tProgram = program;
    use(program);
  }
  static void v4(GLint location, GLsizei count, const GLfloat *v) {
    if (!tInside && settings().noFog && tProgram && location >= 0 && count >= 1 && v && v[0] > 0.5f) {
      const auto &slots = fogSlots(tProgram);
      if (std::find(slots.begin(), slots.end(), location) != slots.end()) {
        const GLfloat far[4] = {1000.f, 1001.f, v[2], v[3]};
        if (count == 1) return vec4v(location, 1, far);
      }
    }
    vec4v(location, count, v);
  }
  static inline decltype(&glDrawArrays) arrays = nullptr;
  static inline decltype(&glDrawElements) elements = nullptr;
  static inline decltype(&glDrawArraysInstanced) arraysI = nullptr;
  static inline decltype(&glDrawElementsInstanced) elementsI = nullptr;
  static inline decltype(&glDrawRangeElements) range = nullptr;

  template <class Call> static void draw(GLsizei count, Call call) {
    if (tInside) return call();
    tInside = true;
    if (!intercept(count)) call();
    tInside = false;
  }
  static void a(GLenum m, GLint first, GLsizei c) { draw(c, [&] { arrays(m, first, c); }); }
  static void e(GLenum m, GLsizei c, GLenum t, const void *i) {
    draw(c, [&] { elements(m, c, t, i); });
  }
  static void ai(GLenum m, GLint first, GLsizei c, GLsizei n) {
    draw(c, [&] { arraysI(m, first, c, n); });
  }
  static void ei(GLenum m, GLsizei c, GLenum t, const void *i, GLsizei n) {
    draw(c, [&] { elementsI(m, c, t, i, n); });
  }
  static void r(GLenum m, GLuint s, GLuint end, GLsizei c, GLenum t, const void *i) {
    draw(c, [&] { range(m, s, end, c, t, i); });
  }
};

void drawIntro(EGLDisplay d, EGLSurface s) {
  EGLint w = 0, h = 0;
  eglQuerySurface(d, s, EGL_WIDTH, &w);
  eglQuerySurface(d, s, EGL_HEIGHT, &h);
  if (w <= 0 || h <= 0) return;
  updateIntro(gRecognised);
  if (!introActive()) return;
  GLint fbo = 0, vp[4];
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
  glGetIntegerv(GL_VIEWPORT, vp);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
  glViewport(0, 0, w, h);
  gOverlay = true;
  const bool painted = paint();
  gOverlay = false;
  (void)painted;
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(fbo));
  glViewport(vp[0], vp[1], vp[2], vp[3]);
}

decltype(&eglSwapBuffers) gSwap = nullptr;
EGLBoolean swapBuffers(EGLDisplay d, EGLSurface s) {
  const EGLContext now = eglGetCurrentContext();
  if (now != gContext) {  // new context: every GL name is stale
    gContext = now;
    resetShader();
    resetPausePanel();
    gProg[0] = gProg[1] = gTex[0] = gTex[1] = gVao = gFaceProgram = 0;
    gImage = EGL_NO_IMAGE_KHR;
    gSerial = 0;
    gKind = -1;
    gFbo = gScaled = 0;
    gScaledW = gScaledH = 0;
    gTexW = gTexH = 0;
    gFaces.clear();
    gRun.clear();
    gPrograms.clear();
    gFogSlots.clear();
  }
  ++gFrame;
  if (gFrame % 600 == 0) {
    gPrograms.clear();
    gFogSlots.clear();
    logLine("frame %ld: %d draws, recognised=%d, video=%d", gFrame, gDraws, gRecognised, hasFrame());
  }
  gDumpLeft = 0;
  if (!gRecognised && (gFrame == 300 || gFrame == 900 || gFrame == 1800 ||
                       (settings().debug && gFrame % 600 == 1))) {
    gDumpLeft = 60;  // describe the next frame for troubleshooting
    logLine("--- draw dump, frame %ld", gFrame);
  }
  // a world frame: plenty of draws and no menu panorama
  if (!introActive() && gDraws > 120 && nowMs() - gPanorama > 1500) {
    EGLint w = 0, h = 0;
    eglQuerySurface(d, s, EGL_WIDTH, &w);
    eglQuerySurface(d, s, EGL_HEIGHT, &h);
    const bool before = tInside;
    tInside = true;
    applyShader(w, h);
    tInside = before;
  }
  gLastDraws = gDraws;
  gDraws = 0;
  gLastSwap = nowMs();
  if (introActive()) {
    const bool before = tInside;
    tInside = true;
    drawIntro(d, s);
    tInside = before;
  }
  {
    EGLint w = 0, h = 0;
    eglQuerySurface(d, s, EGL_WIDTH, &w);
    eglQuerySurface(d, s, EGL_HEIGHT, &h);
    const bool before = tInside;
    tInside = true;
    if (!introActive()) pausePanelFrame(w, h);
    drawEffects(w, h, nowMs() - gPanorama < 1500);
    tInside = before;
  }
  return gSwap(d, s);
}

std::vector<std::pair<void *, void *>> gInstalled;

bool add(void *target, void *detour, void **original) {
  if (!target) return false;
  for (auto &h : gInstalled)
    if (h.first == target) return true;
  if (pl::memory::hook(target, detour, original) != 0) return false;
  gInstalled.emplace_back(target, detour);
  return true;
}

template <int N> void hookSet(void *lib) {
  auto sym = [&](const char *n) -> void * {
    return lib ? dlsym(lib, n) : reinterpret_cast<void *>(eglGetProcAddress(n));
  };
  using H = Hooks<N>;
  add(sym("glUseProgram"), (void *)&H::u, (void **)&H::use);
  add(sym("glUniform4fv"), (void *)&H::v4, (void **)&H::vec4v);
  add(sym("glDrawArrays"), (void *)&H::a, (void **)&H::arrays);
  add(sym("glDrawElements"), (void *)&H::e, (void **)&H::elements);
  add(sym("glDrawArraysInstanced"), (void *)&H::ai, (void **)&H::arraysI);
  add(sym("glDrawElementsInstanced"), (void *)&H::ei, (void **)&H::elementsI);
  add(sym("glDrawRangeElements"), (void *)&H::r, (void **)&H::range);
}

}  // namespace

bool menuVisible() {
  if (introActive()) return nowMs() - gLastSwap < 1200;  // once the screen is drawing
  const int64_t seen = gLastSeen;
  return seen && nowMs() - seen < 1200;  // tolerate short stutters
}

bool installHooks() {
  if (!gInstalled.empty()) return true;
  if (void *v3 = dlopen("libGLESv3.so", RTLD_NOW)) hookSet<0>(v3);
  if (void *v2 = dlopen("libGLESv2.so", RTLD_NOW)) hookSet<1>(v2);
  hookSet<2>(nullptr);
  const size_t draws = gInstalled.size();
  void *egl = dlopen("libEGL.so", RTLD_NOW);
  const bool swap = egl && add(dlsym(egl, "eglSwapBuffers"), (void *)&swapBuffers, (void **)&gSwap);
  logLine("hooks: %zu draw, swap=%d", draws, swap);
  return swap && draws > 0;
}

void removeHooks() {
  for (auto &h : gInstalled) pl::memory::unhook(h.first, h.second);
  gInstalled.clear();
  gLastSeen = 0;
}

}  // namespace gvidra
