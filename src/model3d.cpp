// The glTF title, drawn with its own depth buffer and laid over the frame.
#include "model3d.hpp"
#include "model_data.hpp"
#include "overlay.hpp"
#include "stb_image.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace gvidra {
namespace {
GLuint gProg = 0, gVao = 0, gVbo = 0, gTex = 0, gFbo = 0, gColor = 0, gDepth = 0;
int gW = 0, gH = 0;

GLuint build() {
  const char *src[2] = {R"(#version 300 es
layout(location=0) in vec3 p; layout(location=1) in vec3 n; layout(location=2) in vec2 u;
uniform mat3 R; uniform vec3 S;
out vec2 vU; out float vL;
void main(){
  vec3 q = R * p; float w = (4.0 - q.z) / 4.0;
  vU = u; vL = 0.55 + 0.45 * max(0.0, dot(normalize(R * n), vec3(0.3, 0.5, 0.81)));
  gl_Position = vec4(q.x * S.x, -(q.y * S.y + S.z * w), -q.z * 0.3 * w, w);  // y flipped for drawImage
})", R"(#version 300 es
precision mediump float;
uniform sampler2D T; in vec2 vU; in float vL; out vec4 c;
void main(){ vec4 t = texture(T, vU); if (t.a < 0.05) discard; c = vec4(t.rgb * vL, 1.0); })"};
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
}  // namespace

void drawModel(int w, int h, float t) {
  if (w <= 0 || h <= 0 || t <= 0) return;
  GLint prog, vao, vbo, active, tex, sampler, fbo, rbo, vp[4], depthFunc, cull, front, unpack;
  GLfloat clear[4], clearDepth;
  GLboolean mask[4], depthMask;
  const GLenum caps[] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST};
  GLboolean on[5];
  glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
  glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &vbo);
  glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
  glActiveTexture(GL_TEXTURE0);
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
  glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
  glGetIntegerv(GL_RENDERBUFFER_BINDING, &rbo);
  glGetIntegerv(GL_VIEWPORT, vp);
  glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
  glGetIntegerv(GL_CULL_FACE_MODE, &cull);
  glGetIntegerv(GL_FRONT_FACE, &front);
  glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
  glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
  glGetFloatv(GL_DEPTH_CLEAR_VALUE, &clearDepth);
  glGetBooleanv(GL_COLOR_WRITEMASK, mask);
  glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
  for (int i = 0; i < 5; ++i) { on[i] = glIsEnabled(caps[i]); glDisable(caps[i]); }

  if (!gProg) {
    gProg = build();
    glGenVertexArrays(1, &gVao);
    glGenBuffers(1, &gVbo);
    glBindVertexArray(gVao);
    glBindBuffer(GL_ARRAY_BUFFER, gVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof kModel, kModel, GL_STATIC_DRAW);
    const int size[3] = {3, 3, 2}, at[3] = {0, 3, 6};
    for (int i = 0; i < 3; ++i) {
      glEnableVertexAttribArray(i);
      glVertexAttribPointer(i, size[i], GL_FLOAT, GL_FALSE, 32, reinterpret_cast<void *>(uintptr_t(at[i] * 4)));
    }
    int tw = 0, th = 0, n = 0;
    if (stbi_uc *px = stbi_load_from_memory(kModelPng, sizeof kModelPng, &tw, &th, &n, 4)) {
      glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
      glGenTextures(1, &gTex);
      glBindTexture(GL_TEXTURE_2D, gTex);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
      glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(unpack));
      stbi_image_free(px);
    }
  }
  if (w != gW || h != gH) {
    gW = w;
    gH = h;
    if (!gFbo) { glGenFramebuffers(1, &gFbo); glGenTextures(1, &gColor); glGenRenderbuffers(1, &gDepth); }
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, gColor);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(unpack));
    glBindRenderbuffer(GL_RENDERBUFFER, gDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, w, h);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, gFbo);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gColor, 0);
    glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, gDepth);
  }

  if (gProg && gTex) {
    // pops in, then floats and sways gently; the front of the model faces -Z
    const float in = std::min(1.f, t / 0.35f) - 1, pop = 1 + in * in * (2.7f * in + 1.7f);
    const float yaw = 3.14159265f + 0.22f * std::sin(t * 0.9f), c = std::cos(yaw), s = std::sin(yaw);
    const float cp = std::cos(0.12f), sp = std::sin(0.12f);
    const float m[9] = {c, sp * s, -cp * s, 0, cp, sp, s, -sp * c, cp * c};  // column major
    const float wide = 0.38f * pop;  // share of the screen width: kept small
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, gFbo);
    glViewport(0, 0, w, h);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(0, 0, 0, 0);
    glClearDepthf(1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);  // the model's outline cubes rely on this
    glCullFace(GL_BACK);
    glFrontFace(GL_CW);
    glUseProgram(gProg);
    glUniformMatrix3fv(glGetUniformLocation(gProg, "R"), 1, GL_FALSE, m);
    glUniform3f(glGetUniformLocation(gProg, "S"), wide, wide * w / h, 0.12f + 0.02f * std::sin(t * 1.7f));
    glBindTexture(GL_TEXTURE_2D, gTex);
    glBindSampler(0, 0);
    glBindVertexArray(gVao);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(sizeof kModel / 32));
  }

  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(fbo));
  glBindRenderbuffer(GL_RENDERBUFFER, GLuint(rbo));
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glUseProgram(prog);
  glBindTexture(GL_TEXTURE_2D, tex);
  glBindSampler(0, sampler);
  glActiveTexture(active);
  glDepthFunc(depthFunc);
  glDepthMask(depthMask);
  glCullFace(cull);
  glFrontFace(front);
  glClearColor(clear[0], clear[1], clear[2], clear[3]);
  glClearDepthf(clearDepth);
  glColorMask(mask[0], mask[1], mask[2], mask[3]);
  for (int i = 0; i < 5; ++i) {
    if (on[i]) glEnable(caps[i]);
    else glDisable(caps[i]);
  }
  if (gProg && gTex) drawImage(gColor, 0, 0, float(w), float(h), w, h);
}

void resetModel() { gProg = gVao = gVbo = gTex = gFbo = gColor = gDepth = 0; gW = gH = 0; }
}  // namespace gvidra
