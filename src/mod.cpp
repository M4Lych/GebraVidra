#include "common.hpp"
#include "dlc.hpp"
#include "dreams.hpp"
#include "gacha.hpp"
#include "gamefiles.hpp"
#include "horizon.hpp"
#include "intro.hpp"
#include "platform.hpp"
#include "splash.hpp"

#include <android/log.h>
#include <pl/Mod.hpp>

#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <fstream>

namespace fs = std::filesystem;

namespace gvidra {

Settings &settings() { static Settings s; return s; }
Frame &frame() { static Frame f; return f; }

int64_t nowMs() {
  timespec t{};
  clock_gettime(CLOCK_MONOTONIC, &t);
  return int64_t(t.tv_sec) * 1000 + t.tv_nsec / 1000000;
}

namespace {
std::mutex gLogLock;
fs::path gLogFile;
constexpr const char *kPublicLog = "/storage/emulated/0/Download/GVidra/logs/gvidra.log";
}  // namespace

void setLogFile(const fs::path &path) {
  gLogFile = path;
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  fs::create_directories(fs::path(kPublicLog).parent_path(), ec);
  std::ofstream(gLogFile, std::ios::trunc);
  std::ofstream(kPublicLog, std::ios::trunc);
}

void logLine(const char *fmt, ...) {
  char buf[512];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof buf, fmt, args);
  va_end(args);
  __android_log_print(ANDROID_LOG_INFO, "GVidra", "%s", buf);
  std::lock_guard g(gLogLock);
  if (gLogFile.empty()) return;
  std::ofstream(gLogFile, std::ios::app) << buf << '\n';
  std::ofstream(kPublicLog, std::ios::app) << buf << '\n';
}

}  // namespace gvidra

class GVidraMod {
public:
  static GVidraMod &instance() { static GVidraMod m; return m; }
  GVidraMod() : mSelf(*ll::mod::NativeMod::current()) {}

  bool load() {
    gvidra::setLogFile(mSelf.getModDir() / "logs" / "gvidra.log");
    std::error_code ec;
    for (const char *old : {"button_borderless_light.png", "button_borderless_lighthover.png",
                            "button_borderless_lightpressed.png"}) {
      const auto file = mSelf.getModDir() / "override" / "textures" / "ui" / old;
      if (std::filesystem::remove(file, ec)) gvidra::logLine("removed old button skin %s", old);
    }
    gvidra::logLine("GebraVidra 3.9.0-beta (2026-12-29) - (c) 2026 M4Lych");
    return true;
  }
  bool enable() {
    gvidra::setJavaVm(mSelf.getJavaVM());
    const bool unstable = gvidra::startGuard(mSelf.getModDir());
    gvidra::settings().safeMode = unstable;
    gvidra::startLibrary(mSelf.getModDir(), mSelf.getId());
    if (unstable) {
      gvidra::logLine("safe mode: the last two starts did not finish");
      gvidra::settings().shader = false;  // for this session only
    } else {
      auto &s = gvidra::settings();
      gvidra::applyViewDistance(gvidra::gameFolders(), s.viewChunks);
      gvidra::installDlcContent(mSelf.getModDir(), gvidra::activePack());
      gvidra::startGacha(mSelf.getModDir(), gvidra::activePack());
      if (s.theme || s.noFog || s.space)
        gvidra::installOverrides(mSelf.getModDir() / "override", gvidra::activePack(), s.theme);
    }
    if (!gvidra::installHooks()) {
      gvidra::logLine("video hook installation failed");
      gvidra::removeHooks();
      return true;  // the start screen and settings still work
    }
    gvidra::startDreams(mSelf.getJavaVM());
    gvidra::startTouch();
    if (!unstable && gvidra::settings().loading) gvidra::beginIntro((mSelf.getModDir() / "splash_cache.mp4").string());
    gvidra::startPlayer(mSelf.getJavaVM());
    return true;
  }
  bool disable() {
    gvidra::stopDreams();
    gvidra::stopPlayer();
    gvidra::stopLibrary();
    gvidra::removeHooks();
    gvidra::stopSplash();
    gvidra::removeOverrides();
    return true;
  }

private:
  ll::mod::NativeMod &mSelf;
};

PL_REGISTER_MOD(GVidraMod, GVidraMod::instance())
