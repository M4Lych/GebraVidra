// Adapted from GVidra's pause marker detection.
#include "screenmarker.hpp"
#include "common.hpp"
#include <GLES3/gl3.h>
#include <cstdlib>
namespace gvidra {
namespace {
GLuint gPbo[2] = {0, 0};
int gSlot = 0, gCount = 0;
std::atomic<int64_t> gSeen{0};
constexpr int kScanW = 320, kScanH = 180;
}
bool playScreenVisible() { return nowMs() - gSeen < 700; }
void screenMarkerFrame(int w, int h) {
  if (w <= 0 || h <= 0) return;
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
            if (nowMs() - gSeen > 1000) logLine("play screen open (marker at %d,%d)", x, kScanH - y);
            gSeen = nowMs();
            y = kScanH;
            break;
          }
        }
      glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(pack));
  }
  glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(readFbo));
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(drawFbo));
}
}
