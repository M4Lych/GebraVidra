#include "game_state.hpp"
#include "Offsets2671.hpp"
#include "../common.hpp"
#include <pl/memory/Hook.hpp>

namespace dreams {
namespace {
using Fn8 = void (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
Fn8 gRender = nullptr, gLeave = nullptr, gLoadUrl = nullptr;
std::atomic<bool> gOrePlay{false};
std::atomic<int64_t> gRenderedAt{0};
std::atomic<bool> gLeft{false};

void onRender(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f, uintptr_t g, uintptr_t h) {
  gRenderedAt = gvidra::nowMs();
  gRender(a, b, c, d, e, f, g, h);
}
void onLeave(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f, uintptr_t g, uintptr_t h) {
  gRenderedAt = 0;
  gLeft = true;
  gLeave(a, b, c, d, e, f, g, h);
}
}

// cohtml::ViewImpl::LoadURLImpl(char const*, bool): tells which Ore UI screen is opening.
void onLoadUrl(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f, uintptr_t g, uintptr_t h) {
  if (const auto *url = reinterpret_cast<const char *>(b)) {
    const std::string_view u(url);
    gvidra::logLine("ore ui route: %.200s", url);
    gOrePlay = u.find("/play") != std::string_view::npos || u.find("play_screen") != std::string_view::npos;
  }
  gLoadUrl(a, b, c, d, e, f, g, h);
}

bool installStateHooks() {
  const auto bin = offsets::inspectLoadedLibMinecraftPe();
  if (!bin.baseAddress || !bin.buildIdMatches) {
    gvidra::logLine("state hooks skipped: unsupported build id %s", bin.buildIdHex.c_str());
    return false;
  }
  auto hook = [&](uintptr_t rva, Fn8 detour, Fn8 &original) {
    return pl::memory::hook(reinterpret_cast<void *>(bin.baseAddress + rva), reinterpret_cast<void *>(detour),
                            reinterpret_cast<void **>(&original)) == 0;
  };
  const bool ok = hook(offsets::kInGamePlayScreenRender, onRender, gRender) &
                  hook(offsets::kClientInstanceRequestLeaveGame, onLeave, gLeave) &
                  hook(offsets::kCohtmlViewLoadUrlImpl, onLoadUrl, gLoadUrl);
  gvidra::logLine("state hooks: %d", ok);
  return ok;
}
bool inWorld() { return gvidra::nowMs() - gRenderedAt < 1000; }
bool takeOrePlay() { return gOrePlay.exchange(false); }
bool takeLeftWorld() { return gLeft.exchange(false); }
}
