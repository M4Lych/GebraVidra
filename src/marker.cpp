#include "marker.hpp"
#include "common.hpp"

#include <GLES3/gl3.h>

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <vector>

namespace gvidra {
namespace {
constexpr int kW = 320, kH = 180;  // corner area, past the phone's safe margin
GLuint gPbo[2] = {0, 0};
int gSlot = 0, gCount = 0;
std::atomic<int64_t> gStart{0}, gWorlds{0};

std::atomic<int64_t> gAsk{0};  // when the search started, 0 = idle
std::mutex gSpotLock;
ButtonSpot gSpot{};
int gSpotState = -1, gAttempt = 0;

// The dot's colour tells how the button is laid out next to it (see assets.cpp).
struct Box { int count = 0, x0 = 1 << 30, x1 = 0, y0 = 1 << 30, y1 = 0; };
void searchCreate(int w, int h) {
  const int64_t age = nowMs() - gAsk;
  if (age < 250) return;  // give the menu a moment after the WebView closes
  static const int colour[3][3] = {{201, 110, 19}, {19, 110, 201}, {201, 19, 60}};
  std::vector<uint8_t> px(size_t(w) * h * 4);
  GLint readFbo = 0, pack = 0;
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
  glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
  GLint rowLength = 0;
  glGetIntegerv(GL_PACK_ROW_LENGTH, &rowLength);
  glPixelStorei(GL_PACK_ROW_LENGTH, 0);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  glPixelStorei(GL_PACK_ROW_LENGTH, rowLength);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(pack));
  glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(readFbo));

  Box box[3];
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const uint8_t *c = &px[(size_t(y) * w + x) * 4];
      for (int k = 0; k < 3; ++k)
        if (std::abs(c[0] - colour[k][0]) < 8 && std::abs(c[1] - colour[k][1]) < 8 &&
            std::abs(c[2] - colour[k][2]) < 8) {
          Box &b = box[k];
          const int top = h - 1 - y;  // GL rows start at the bottom
          ++b.count;
          b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x + 1);
          b.y0 = std::min(b.y0, top); b.y1 = std::max(b.y1, top + 1);
        }
    }
  std::lock_guard g(gSpotLock);
  for (int k = 0; k < 3; ++k) {
    const Box &b = box[k];
    if (b.count < 4) continue;
    const float unit = (b.x1 - b.x0) / 4.f;  // the dot is 4 UI units wide
    const float cx = (b.x0 + b.x1) / 2.f, cy = (b.y0 + b.y1) / 2.f;
    static const float corner[3][2] = {{14, 14}, {40, 12}, {7, 7}};
    if (k == 0) gSpot = {b.x0 + corner[gAttempt][0] * unit, b.y0 + corner[gAttempt][1] * unit,
                         float(w), float(h)};  // dot on the corner
    else if (k == 1) gSpot = {cx, b.y1 + 14 * unit, float(w), float(h)};                // dot above
    else gSpot = {b.x1 + 14 * unit, cy, float(w), float(h)};                            // dot on the left
    gSpotState = 1;
    gAsk = 0;
    logLine("create button at %.0f,%.0f (layout %d)", gSpot.x, gSpot.y, k);
    return;
  }
  if (age > 2000) {
    gSpotState = -1;
    gAsk = 0;
    logLine("create button not found on screen");
  }
}
}  // namespace

void findCreateButton(int attempt) {
  std::lock_guard g(gSpotLock);
  gAttempt = std::clamp(attempt, 0, 2);
  gSpotState = 0;
  gAsk = nowMs();
}
int pollCreateButton(ButtonSpot &spot) {
  std::lock_guard g(gSpotLock);
  spot = gSpot;
  // no frames drawn at all: do not wait forever
  if (gSpotState == 0 && gAsk && nowMs() - gAsk > 3000) { gSpotState = -1; gAsk = 0; }
  return gSpotState;
}

bool startScreenOpen() { return gStart && nowMs() - gStart < 450; }
bool worldScreenOpen() { return gWorlds && nowMs() - gWorlds < 450; }
void resetMarkers() { gPbo[0] = gPbo[1] = 0; }

// Reads through a buffer object so the GPU is never stalled.
void markerFrame(int w, int h) {
  if (++gCount % 5 || w < kW || h < kH) return;
  if (gAsk) searchCreate(w, h);
  GLint readFbo = 0, pack = 0;
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
  glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
  if (!gPbo[0]) {
    glGenBuffers(2, gPbo);
    for (GLuint b : gPbo) {
      glBindBuffer(GL_PIXEL_PACK_BUFFER, b);
      glBufferData(GL_PIXEL_PACK_BUFFER, kW * kH * 4, nullptr, GL_STREAM_READ);
    }
  }
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, gPbo[gSlot]);
  glReadPixels(0, h - kH, kW, kH, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  gSlot ^= 1;
  glBindBuffer(GL_PIXEL_PACK_BUFFER, gPbo[gSlot]);
  if (auto *px = static_cast<const uint8_t *>(
          glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, kW * kH * 4, GL_MAP_READ_BIT))) {
    auto like = [](const uint8_t *c, int r, int g, int b) {
      return std::abs(c[0] - r) < 8 && std::abs(c[1] - g) < 8 && std::abs(c[2] - b) < 8;
    };
    for (int i = 0; i < kW * kH; i += 2) {
      const uint8_t *c = px + size_t(i) * 4;
      if (like(c, 201, 19, 140)) { gStart = nowMs(); break; }
      if (like(c, 19, 201, 87)) {
        if (!worldScreenOpen()) logLine("world screen open");
        gWorlds = nowMs();
        break;
      }
    }
    glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
  }
  glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(pack));
  glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(readFbo));
}
}  // namespace gvidra
