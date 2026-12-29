#include "intro.hpp"
#include "common.hpp"
#include "gacha.hpp"
#include "overlay.hpp"
#include "splash.hpp"

#include <pl/Input.hpp>

#include <algorithm>
#include <cmath>
#include <map>

namespace gvidra {
namespace {
constexpr int64_t kBurst = 600, kReveal = 650, kRipple = 420;
// seconds of the first act: how long the video stays / the old studio animation
constexpr float kVideoSeconds = 5.0f, kStudioSeconds = 3.0f;
constexpr float kWindowSeconds = 0.75f;  // the square window that opens afterwards
std::atomic<bool> gActive{false};
int64_t gStart = 0, gOut = 0;  // GL thread
std::atomic<int64_t> gReveal{0};

struct Tap { float x, y; int64_t at; };
std::mutex gTapLock;
std::vector<Tap> gTaps;
struct Finger { float x, y; int64_t at; };
std::map<int, Finger> gFingers;

bool onTouch(const pl::input::TouchEvent &e) {
  const int action = e.action & 0xff;
  const int64_t now = nowMs();
  if (!gActive && gachaTouch(action, e.x, e.y)) return true;
  std::lock_guard g(gTapLock);
  if (action == 0 || action == 5) {
    gFingers[e.pointerId] = {e.x, e.y, now};
  } else if (action == 1 || action == 6) {
    const auto it = gFingers.find(e.pointerId);
    // a short press that stayed put is a tap on something, not a drag
    if (it != gFingers.end() && now - it->second.at < 350 &&
        std::hypot(e.x - it->second.x, e.y - it->second.y) < 30) {
      if (gTaps.size() > 7) gTaps.erase(gTaps.begin());
      gTaps.push_back({e.x, e.y, now});
    }
    gFingers.erase(e.pointerId);
  }
  return gActive;  // the hidden menu must not receive touches
}
}  // namespace

void startTouch() {
  static bool registered = false;
  if (!registered) pl::input::registerTouchCallback(onTouch);
  registered = true;
}
void beginIntro() {
  gStart = gOut = 0;
  gActive = true;
  startSplash();
}
bool introActive() { return gActive; }

void drawIntroFrame(int w, int h, bool menuReady) {
  if (!gActive) return;
  const int64_t now = nowMs();
  if (!gStart) gStart = now;
  const int64_t age = now - gStart;
  playSplash();
  const bool video = !splashFailed();
  const float firstAct = video ? kVideoSeconds : kStudioSeconds;
  const int64_t minimum = int64_t(firstAct * 1000) + 4200;
  // leave once the menu is ready (or clearly never going to be recognised)
  if (!gOut && age >= minimum && (menuReady || age > 25000)) gOut = now;
  const float burst = gOut ? std::min(1.f, float(now - gOut) / kBurst) : 0.f;
  if (burst >= 1.f) {
    gActive = false;
    gReveal = now;
    stopSplash();
    logLine("intro finished after %lld ms", static_cast<long long>(age));
    return;
  }
  const float seconds = float(age) / 1000.f;
  const float progress = gOut ? 1.f : std::min(0.92f, 1.f - std::exp(-seconds / 4.f));
  static scene::Mesh mesh;
  mesh.clear();
  if (!video) {
    scene::intro(mesh, float(w), float(h), seconds, burst, progress);
    drawMesh(mesh, w, h);
    return;
  }
  const float since = seconds - kVideoSeconds, open = since / kWindowSeconds;
  if (open <= 0) {  // act 1: the video, full screen
    if (!drawSplash(w, h, 0, 0)) {  // decoder still warming up: the video's pink
      scene::rect(mesh, 0, 0, float(w), float(h), {1.f, 0.188f, 0.341f});
      drawMesh(mesh, w, h);
    }
    return;
  }
  scene::cave(mesh, float(w), float(h), since);
  drawMesh(mesh, w, h);
  mesh.clear();
  if (open < 1) {  // the video's last picture around the growing window
    const float e = open * open, hw = w * 0.55f * e, hh = h * 0.55f * e;
    drawSplash(w, h, std::max(1.f, hw), std::max(1.f, hh));
    scene::rim(mesh, float(w), float(h), hw, hh, open);
  }
  scene::front(mesh, float(w), float(h), since, open, burst, progress);
  drawMesh(mesh, w, h);
}
float introShade() {
  const int64_t since = gReveal;
  if (!since || gActive) return 0.f;
  return 1.f - std::clamp(float(nowMs() - since) / float(kReveal), 0.f, 1.f);
}
std::vector<Ripple> ripples() {
  const int64_t now = nowMs();
  std::lock_guard g(gTapLock);
  std::erase_if(gTaps, [now](const Tap &t) { return now - t.at >= kRipple; });
  std::vector<Ripple> out;
  for (auto &t : gTaps) out.push_back({t.x, t.y, float(now - t.at) / kRipple});
  return out;
}
}  // namespace gvidra
