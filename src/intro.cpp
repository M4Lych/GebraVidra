#include "intro.hpp"
#include "common.hpp"
#include "pausepanel.hpp"

#include <pl/Input.hpp>

#include <algorithm>
#include <cmath>
#include <map>

namespace gvidra {
namespace {
constexpr int64_t kFadeIn = 400, kFadeOut = 350, kReveal = 650, kRipple = 420;
std::atomic<bool> gActive{false}, gEnded{false};
int64_t gStart = 0, gEndedAt = 0;
std::atomic<int64_t> gOut{0}, gReveal{0};

struct Tap { float x, y; int64_t at; };
std::mutex gTapLock;
std::vector<Tap> gTaps;
struct Finger { float x, y; int64_t at; };
std::map<int, Finger> gFingers;

bool onTouch(const pl::input::TouchEvent &e) {
  const int action = e.action & 0xff;
  const int64_t now = nowMs();
  if (!gActive && pausePanelTouch(action, e.x, e.y)) return true;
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
  gStart = 0;
  gActive = true;
}
bool introActive() { return gActive; }
void introVideoFinished() {
  gEndedAt = nowMs();
  gEnded = true;
}
void endIntro(const char *why) {
  if (!gActive.exchange(false)) return;
  gReveal = nowMs();
  logLine("loading video closed: %s", why);
  ++settings().revision;  // the player moves on to the menu playlist
}
void updateIntro(bool menuReady) {
  if (!gActive) return;
  const int64_t now = nowMs();
  if (!gStart) gStart = now;
  if (gOut) {
    if (now - gOut >= kFadeOut) endIntro("finished");
  } else if (gEnded && (menuReady || now - gEndedAt > 15000)) {
    gOut = now;  // video is over and the menu is ready: fade out
  } else if (now - gStart > 180000) {
    endIntro("time limit");
  }
}
float introShade() {
  const int64_t now = nowMs();
  auto part = [now](int64_t since, int64_t length) {
    return std::clamp(float(now - since) / float(length), 0.f, 1.f);
  };
  if (gActive) {
    if (gOut) return part(gOut, kFadeOut);
    return gStart ? 1.f - part(gStart, kFadeIn) : 0.f;
  }
  return gReveal ? 1.f - part(gReveal, kReveal) : 0.f;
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
