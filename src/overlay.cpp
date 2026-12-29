#include "overlay.hpp"
#include "common.hpp"

namespace gvidra {
namespace {
GLuint gColour = 0, gTextured = 0, gVao = 0, gVbo = 0;

GLuint link(const char *vs, const char *fs) {
  const char *src[2] = {vs, fs};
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
  logLine("overlay shader failed");
  glDeleteProgram(program);
  return 0;
}

const char *kVs = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColour;
uniform vec2 uScreen;
out vec4 vColour;
out vec2 vUv;
void main(){
  vColour = aColour;
  vUv = aColour.xy;
  gl_Position = vec4(aPos.x / uScreen.x * 2.0 - 1.0, 1.0 - aPos.y / uScreen.y * 2.0, 0.0, 1.0);
})";
const char *kColourFs = R"(#version 300 es
precision mediump float;
in vec4 vColour;
out vec4 colour;
void main(){ colour = vColour; })";
const char *kImageFs = R"(#version 300 es
precision mediump float;
uniform sampler2D uTex;
in vec2 vUv;
out vec4 colour;
void main(){ colour = texture(uTex, vUv); })";

void render(const scene::Mesh &mesh, GLuint texture, int w, int h, bool here = false) {
  if (mesh.empty() || w <= 0 || h <= 0) return;
  GLint prog, vao, vbo, active, tex, sampler, fbo, vp[4], srcRgb, dstRgb, srcA, dstA;
  GLboolean mask[4];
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
  glGetIntegerv(GL_VIEWPORT, vp);
  glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
  glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
  glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcA);
  glGetIntegerv(GL_BLEND_DST_ALPHA, &dstA);
  glGetBooleanv(GL_COLOR_WRITEMASK, mask);
  for (int i = 0; i < 5; ++i) { on[i] = glIsEnabled(caps[i]); glDisable(caps[i]); }

  if (!gVao) {
    gColour = link(kVs, kColourFs);
    gTextured = link(kVs, kImageFs);
    glGenVertexArrays(1, &gVao);
    glGenBuffers(1, &gVbo);
    glBindVertexArray(gVao);
    glBindBuffer(GL_ARRAY_BUFFER, gVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(scene::Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(scene::Vertex), reinterpret_cast<void *>(8));
  }
  const GLuint program = texture ? gTextured : gColour;
  if (program) {
    if (!here) {
      glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
      glViewport(0, 0, w, h);
    }
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(program);
    glUniform2f(glGetUniformLocation(program, "uScreen"), float(w), float(h));
    if (texture) {
      glBindTexture(GL_TEXTURE_2D, texture);
      glBindSampler(0, 0);
    }
    glBindVertexArray(gVao);
    glBindBuffer(GL_ARRAY_BUFFER, gVbo);
    glBufferData(GL_ARRAY_BUFFER, mesh.size() * sizeof(scene::Vertex), mesh.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(mesh.size()));
  }

  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glUseProgram(prog);
  glBindTexture(GL_TEXTURE_2D, tex);
  glBindSampler(0, sampler);
  glActiveTexture(active);
  glBlendFuncSeparate(srcRgb, dstRgb, srcA, dstA);
  glColorMask(mask[0], mask[1], mask[2], mask[3]);
  for (int i = 0; i < 5; ++i) {
    if (on[i]) glEnable(caps[i]);
    else glDisable(caps[i]);
  }
}
}  // namespace

void drawMesh(const scene::Mesh &mesh, int w, int h) { render(mesh, 0, w, h); }

void drawMeshHere(const scene::Mesh &mesh, int w, int h) { render(mesh, 0, w, h, true); }

void drawImage(GLuint texture, float x, float y, float w, float h, int width, int height) {
  scene::Mesh m;  // the colour channels carry the texture coordinates
  scene::rect(m, x, y, w, h, {0, 0, 0, 1});
  static const float uv[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
  for (int i = 0; i < 6; ++i) {
    m[i].r = uv[i][0];
    m[i].g = uv[i][1];
  }
  render(m, texture, width, height);
}

void resetOverlay() { gColour = gTextured = gVao = gVbo = 0; }
}  // namespace gvidra
