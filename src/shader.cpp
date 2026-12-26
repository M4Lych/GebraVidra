// "Dungeon light": a post-process over the finished world frame. Warm highlights,
// cool shadows, soft glow, gentle sharpening and darkened corners.
#include "common.hpp"
#include "intro.hpp"

#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>

namespace gvidra {
namespace {
GLuint gProgram = 0, gCopy = 0, gHalf = 0, gFbo = 0, gVao = 0;
int gW = 0, gH = 0;
bool gFailed = false;
GLuint gFx = 0, gFxVao = 0;

const char *kFxVertex = R"(#version 300 es
uniform vec4 uRect;
out vec2 vAt;
void main(){
  vAt = vec2(float((gl_VertexID & 1) * 2 - 1), float((gl_VertexID & 2) - 1));
  gl_Position = vec4(uRect.xy + vAt * uRect.zw, 0.0, 1.0);
})";

const char *kFxFragment = R"(#version 300 es
precision mediump float;
uniform vec4 uColor;
uniform float uAge;
in vec2 vAt;
out vec4 color;
void main(){
  float a = uColor.a;
  if (uAge < -1.5) {
    a *= max(1.0 - length(vAt), 0.0);
  } else if (uAge >= 0.0) {
    float d = length(vAt);
    float ring = smoothstep(0.16, 0.0, abs(d - (0.2 + 0.72 * uAge)));
    float core = (1.0 - smoothstep(0.0, 0.45, d)) * (1.0 - uAge) * 0.6;
    a *= max(ring, core) * (1.0 - uAge);
  }
  color = vec4(uColor.rgb, a);
})";

const char *kVertex = R"(#version 300 es
out vec2 vUv;
void main(){
  vec2 p = vec2(float((gl_VertexID & 1) * 2 - 1), float((gl_VertexID & 2) - 1));
  vUv = p * 0.5 + 0.5;
  gl_Position = vec4(p, 0.0, 1.0);
})";

const char *kFragment = R"(#version 300 es
precision highp float;
uniform sampler2D uTex, uSoft;
uniform vec2 uPixel;
uniform float uPower, uGlow, uVignette, uCrisp, uWarmth;
in vec2 vUv;
out vec4 color;
vec3 bright(float lod, float spread){
  vec3 sum = vec3(0.0);
  for (int i = 0; i < 4; ++i) {
    vec2 o = vec2((i & 1) == 0 ? -1.0 : 1.0, (i & 2) == 0 ? -1.0 : 1.0) * uPixel * spread;
    sum += max(textureLod(uSoft, vUv + o, lod).rgb - 0.62, 0.0);
  }
  return sum * 0.25;
}
void main(){
  vec3 src = textureLod(uTex, vUv, 0.0).rgb;
  vec3 around = textureLod(uTex, vUv + vec2(uPixel.x, 0.0), 0.0).rgb
              + textureLod(uTex, vUv - vec2(uPixel.x, 0.0), 0.0).rgb
              + textureLod(uTex, vUv + vec2(0.0, uPixel.y), 0.0).rgb
              + textureLod(uTex, vUv - vec2(0.0, uPixel.y), 0.0).rgb;
  vec3 c = clamp(src + (src * 4.0 - around) * 0.25 * uCrisp, 0.0, 1.0);
  if (uGlow > 0.0)
    c += (bright(2.0, 6.0) + bright(3.0, 14.0) + bright(4.0, 28.0)) * uGlow * vec3(1.25, 1.05, 0.8);
  float luma = dot(c, vec3(0.299, 0.587, 0.114));
  vec3 tint = mix(vec3(0.84, 0.97, 1.16), vec3(1.14, 1.02, 0.86), smoothstep(0.12, 0.7, luma));
  c *= mix(vec3(1.0), tint, uWarmth);
  c = mix(vec3(dot(c, vec3(0.299, 0.587, 0.114))), c, 1.16);
  c = (c - 0.5) * 1.1 + 0.5;
  c *= 1.0 - uVignette * smoothstep(0.35, 0.85, length(vUv - 0.5));
  color = vec4(mix(src, clamp(c, 0.0, 1.0), uPower), 1.0);
})";

GLuint link(const char *vs, const char *fs) {
  const char *sources[2] = {vs, fs};
  const GLuint program = glCreateProgram();
  for (int i = 0; i < 2; ++i) {
    GLuint s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
    glShaderSource(s, 1, &sources[i], nullptr);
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
bool build() {
  gProgram = link(kVertex, kFragment);
  if (gProgram) glGenVertexArrays(1, &gVao);
  return gProgram != 0;
}
}  // namespace

void resetShader() {  // after the GL context changes
  gProgram = gCopy = gHalf = gFbo = gVao = gFx = gFxVao = 0;
  gW = gH = 0;
}

void applyShader(int w, int h) {
  Settings &s = settings();
  if (!s.shader || gFailed || w <= 0 || h <= 0) return;
  GLint prog, vao, active, tex, sampler, readFbo, drawFbo, vp[4];
  GLboolean mask[4];
  const GLenum caps[] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST};
  GLboolean on[5];
  glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
  glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
  glActiveTexture(GL_TEXTURE0);
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
  glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
  glGetIntegerv(GL_VIEWPORT, vp);
  glGetBooleanv(GL_COLOR_WRITEMASK, mask);
  for (int i = 0; i < 5; ++i) { on[i] = glIsEnabled(caps[i]); glDisable(caps[i]); }

  if (!gProgram && !build()) { gFailed = true; logLine("shader: link failed"); }
  if (!gFailed) {
    if (w != gW || h != gH) {
      auto make = [](GLuint &t, int tw, int th, int levels, GLenum filter) {
        if (t) glDeleteTextures(1, &t);
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glTexStorage2D(GL_TEXTURE_2D, levels, GL_RGBA8, tw, th);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      };
      const int hw = std::max(1, w / 2), hh = std::max(1, h / 2);
      int levels = 1;
      while ((std::max(hw, hh) >> levels) && levels < 6) ++levels;
      make(gCopy, w, h, 1, GL_LINEAR);
      make(gHalf, hw, hh, levels, GL_LINEAR_MIPMAP_LINEAR);
      if (!gFbo) glGenFramebuffers(1, &gFbo);
      gW = w;
      gH = h;
    }
    while (glGetError() != GL_NO_ERROR) {}
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, gFbo);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gCopy, 0);
    glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (glGetError() != GL_NO_ERROR) {
      gFailed = true;
      logLine("shader: this device cannot copy the screen, shader off");
    } else {
      // unit 1 carries the small blurry copy used for the glow
      GLint tex1 = 0, sampler1 = 0;
      glActiveTexture(GL_TEXTURE1);
      glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
      glGetIntegerv(GL_SAMPLER_BINDING, &sampler1);
      if (s.glow > 0) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, gFbo);
        GLint small = 0;
        glGenFramebuffers(1, reinterpret_cast<GLuint *>(&small));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, small);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gHalf, 0);
        glBlitFramebuffer(0, 0, w, h, 0, 0, std::max(1, w / 2), std::max(1, h / 2),
                          GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glDeleteFramebuffers(1, reinterpret_cast<GLuint *>(&small));
        glBindTexture(GL_TEXTURE_2D, gHalf);
        glGenerateMipmap(GL_TEXTURE_2D);
      }
      glBindTexture(GL_TEXTURE_2D, gHalf);
      glBindSampler(1, 0);
      glActiveTexture(GL_TEXTURE0);
      glBindTexture(GL_TEXTURE_2D, gCopy);
      glBindSampler(0, 0);
      glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
      glViewport(0, 0, w, h);
      glUseProgram(gProgram);
      glUniform1i(glGetUniformLocation(gProgram, "uSoft"), 1);
      auto set = [](const char *name, int percent, float scale) {
        glUniform1f(glGetUniformLocation(gProgram, name), std::clamp(percent, 0, 100) / 100.f * scale);
      };
      glUniform2f(glGetUniformLocation(gProgram, "uPixel"), 1.f / w, 1.f / h);
      set("uPower", s.shaderPower, 1.f);
      set("uGlow", s.glow, 1.4f);
      set("uVignette", s.vignette, 0.9f);
      set("uCrisp", s.crisp, 1.2f);
      set("uWarmth", s.warmth, 1.f);
      glBindVertexArray(gVao);
      glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
      glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
      glActiveTexture(GL_TEXTURE1);
      glBindTexture(GL_TEXTURE_2D, tex1);
      glBindSampler(1, sampler1);
      glActiveTexture(GL_TEXTURE0);
    }
  }

  glBindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  glBindVertexArray(vao);
  glUseProgram(prog);
  glBindTexture(GL_TEXTURE_2D, tex);
  glBindSampler(0, sampler);
  glActiveTexture(active);
  glColorMask(mask[0], mask[1], mask[2], mask[3]);
  for (int i = 0; i < 5; ++i)
    if (on[i]) glEnable(caps[i]);
}

void drawEffects(int w, int h, bool menuOnScreen) {
  if (w <= 0 || h <= 0) return;
  const float shade = introShade();
  auto taps = ripples();
  const int mode = settings().tapEffect;
  if (mode == 0 || (mode == 1 && !menuOnScreen) || introActive()) taps.clear();
  const bool embers = settings().embers && menuOnScreen && !introActive();
  if (shade <= 0 && taps.empty() && !embers) return;

  GLint prog, vao, fbo, vp[4], srcRgb, dstRgb, srcA, dstA;
  GLboolean mask[4];
  const GLenum caps[] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST};
  GLboolean on[5];
  glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
  glGetIntegerv(GL_VIEWPORT, vp);
  glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
  glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
  glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcA);
  glGetIntegerv(GL_BLEND_DST_ALPHA, &dstA);
  glGetBooleanv(GL_COLOR_WRITEMASK, mask);
  for (int i = 0; i < 5; ++i) { on[i] = glIsEnabled(caps[i]); glDisable(caps[i]); }

  if (!gFx && (gFx = link(kFxVertex, kFxFragment))) glGenVertexArrays(1, &gFxVao);
  if (gFx) {
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(gFx);
    glBindVertexArray(gFxVao);
    const GLint rect = glGetUniformLocation(gFx, "uRect"), color = glGetUniformLocation(gFx, "uColor"),
                age = glGetUniformLocation(gFx, "uAge");
    if (shade > 0) {
      glUniform4f(rect, 0, 0, 1, 1);
      glUniform4f(color, 0, 0, 0, shade);
      glUniform1f(age, -1);
      glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    if (embers) {  // sparks drifting up; positions come straight from the clock
      const float t = float(nowMs() % 3600000) / 1000.f;
      for (int i = 0; i < 26; ++i) {
        const float seed = std::fmod(i * 0.618034f, 1.f), pace = 0.035f + 0.05f * std::fmod(i * 0.37f, 1.f);
        const float rise = std::fmod(t * pace + i * 0.137f, 1.f);
        const float x = seed * 2 - 1 + 0.04f * std::sin(t * 0.8f + i);
        const float size = h * (0.004f + 0.006f * std::fmod(i * 0.29f, 1.f));
        glUniform4f(rect, x, rise * 2.1f - 1.05f, size / w * 2, size / h * 2);
        glUniform4f(color, 1.0f, 0.62f + 0.25f * seed, 0.25f, 0.55f * std::sin(rise * 3.14159f));
        glUniform1f(age, -2);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
      }
    }
    const float radius = h * 0.075f;
    for (const Ripple &r : taps) {
      glUniform4f(rect, r.x / w * 2 - 1, 1 - r.y / h * 2, radius / w * 2, radius / h * 2);
      glUniform4f(color, 1.0f, 0.82f, 0.42f, 0.9f);
      glUniform1f(age, r.age);
      glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
  }

  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  glBindVertexArray(vao);
  glUseProgram(prog);
  glBlendFuncSeparate(srcRgb, dstRgb, srcA, dstA);
  glColorMask(mask[0], mask[1], mask[2], mask[3]);
  for (int i = 0; i < 5; ++i) {
    if (on[i]) glEnable(caps[i]);
    else glDisable(caps[i]);
  }
}
}  // namespace gvidra
