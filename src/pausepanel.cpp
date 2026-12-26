#include "pausepanel.hpp"
#include "common.hpp"
#include "cosmetics.hpp"

#include <GLES3/gl3.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace gvidra {
namespace {
GLuint gPbo[2] = {0, 0};
int gSlot = 0, gCount = 0;
std::atomic<int64_t> gSeen{0};
std::atomic<int> gW{0}, gH{0};
int gDownRow = -1;
// The dot sits in the top-left corner of the menu, after the phone's safe margin.
constexpr int kScanW = 320, kScanH = 180;
int gDotX = -1, gDotY = -1;

struct Rect { int x, y, w, h; };  // y measured from the top
Rect panel() {
  const int w = gW, h = gH;
  return {int(w * 0.70f), int(h * 0.15f), int(w * 0.28f), int(h * 0.63f)};
}
constexpr int kRows = 8;  // title, six categories, note
int rowAt(float x, float y) {
  const Rect p = panel();
  if (x < p.x || x > p.x + p.w || y < p.y || y > p.y + p.h) return -1;
  return std::min(kRows - 1, int((y - p.y) * kRows / p.h));
}

// 5x7 font, one byte per column, low bit on top: 0-9 then A-Z
const uint8_t kFont[36][5] = {
    {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},
    {60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
    {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},
    {62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},
    {70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
    {7,8,112,8,7},{97,81,73,69,67}};

void box(int x, int y, int w, int h, float r, float g, float b) {  // y from the top
  glScissor(x, gH - y - h, w, h);
  glClearColor(r, g, b, 1);
  glClear(GL_COLOR_BUFFER_BIT);
}
void text(int x, int y, const std::string &s, int unit, int maxWidth, float r, float g, float b) {
  for (size_t i = 0; i < s.size() && int(i + 1) * 6 * unit <= maxWidth; ++i) {
    const unsigned char ch = static_cast<unsigned char>(toupper(static_cast<unsigned char>(s[i])));
    const int index = isdigit(ch) ? ch - '0' : (ch >= 'A' && ch <= 'Z') ? ch - 'A' + 10 : -1;
    if (index < 0) continue;
    for (int col = 0; col < 5; ++col)
      for (int row = 0; row < 7; ++row)
        if (kFont[index][col] >> row & 1)
          box(x + int(i) * 6 * unit + col * unit, y + row * unit, unit, unit, r, g, b);
  }
}

void draw() {
  const Rect p = panel();
  const int row = p.h / kRows, unit = std::max(2, row / 18);
  box(p.x - 3, p.y - 3, p.w + 6, p.h + 6, 0.78f, 0.64f, 0.36f);
  box(p.x, p.y, p.w, p.h, 0.04f, 0.05f, 0.09f);
  text(p.x + unit * 4, p.y + row / 2 - unit * 4, "COSMETICS", unit + 1, p.w, 0.96f, 0.8f, 0.45f);
  for (int c = 0; c < 6; ++c) {
    const int y = p.y + row * (c + 1);
    box(p.x + unit * 2, y + unit, p.w - unit * 4, row - unit * 2, 0.11f, 0.13f, 0.2f);
    const auto worn = chosenCosmetic(c);
    text(p.x + unit * 4, y + unit * 3, kCategories[c], unit, p.w - unit * 6, 0.62f, 0.66f, 0.8f);
    text(p.x + unit * 4, y + row - unit * 10, worn.empty() ? "NONE" : worn, unit, p.w - unit * 6, 1, 1, 1);
  }
  text(p.x + unit * 4, p.y + row * 7 + row / 2 - unit * 3, "RESTART TO APPLY", unit, p.w - unit * 6,
       0.62f, 0.66f, 0.8f);
}
}  // namespace

void resetPausePanel() {
  gPbo[0] = gPbo[1] = 0;
  gCount = 0;
}

void pausePanelFrame(int w, int h) {
  if (w <= 0 || h <= 0) return;
  gW = w;
  gH = h;
  GLint readFbo = 0, drawFbo = 0, pack = 0;
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
  glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
  // every few frames, fetch the marker pixel without stalling the GPU
  if (++gCount % 6 == 0 && w >= kScanW && h >= kScanH) {
    if (!gPbo[0]) {
      glGenBuffers(2, gPbo);
      for (GLuint b : gPbo) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, b);
        glBufferData(GL_PIXEL_PACK_BUFFER, kScanW * kScanH * 4, nullptr, GL_STREAM_READ);
      }
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, gPbo[gSlot]);
    glReadPixels(0, h - kScanH, kScanW, kScanH, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    gSlot ^= 1;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, gPbo[gSlot]);
    if (auto *px = static_cast<const uint8_t *>(glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, kScanW * kScanH * 4, GL_MAP_READ_BIT))) {
      for (int y = 0; y < kScanH; y += 2)
        for (int x = 0; x < kScanW; x += 2) {
          const uint8_t *c = px + (size_t(y) * kScanW + x) * 4;
          if (std::abs(c[0] - 19) < 8 && std::abs(c[1] - 201) < 8 && std::abs(c[2] - 87) < 8) {
            if (nowMs() - gSeen > 1000) logLine("pause menu open (marker at %d,%d)", x, kScanH - y);
            gSeen = nowMs();
            gDotX = x;
            gDotY = kScanH - y;
            y = kScanH;
            break;
          }
        }
      glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(pack));
  }
  if (nowMs() - gSeen < 400) {
    GLfloat clear[4];
    GLint scissorBox[4];
    GLboolean mask[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
    glGetIntegerv(GL_SCISSOR_BOX, scissorBox);
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glEnable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    draw();
    glClearColor(clear[0], clear[1], clear[2], clear[3]);
    glScissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
    glColorMask(mask[0], mask[1], mask[2], mask[3]);
    if (!scissor) glDisable(GL_SCISSOR_TEST);
  }
  glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(readFbo));
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(drawFbo));
}

bool pausePanelTouch(int action, float x, float y) {
  if (nowMs() - gSeen >= 400) return false;
  const int row = rowAt(x, y);
  if (action == 0 || action == 5) gDownRow = row;
  if ((action == 1 || action == 6) && row >= 1 && row <= 6 && row == gDownRow) cycleCosmetic(row - 1);
  return row >= 0;
}
}  // namespace gvidra
