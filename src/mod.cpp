#include "common.hpp"
#include "dlc.hpp"
#include "embedded.hpp"
#include "gamedata.hpp"
#include "horizon.hpp"
#include "intro.hpp"
#include "platform.hpp"
#include "dreams/game_state.hpp"
#include "dreams/host.hpp"

#include <android/log.h>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>
#include <pl/ModMenuConfig.hpp>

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
}
void setLogFile(const fs::path &path) {
  gLogFile = path;
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  std::ofstream(gLogFile, std::ios::trunc);
}
void logLine(const char *fmt, ...) {
  char buf[512];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof buf, fmt, args);
  va_end(args);
  __android_log_print(ANDROID_LOG_INFO, "DreamsGVidra", "%s", buf);
  std::lock_guard g(gLogLock);
  if (!gLogFile.empty()) std::ofstream(gLogFile, std::ios::app) << buf << '\n';
}
}  // namespace gvidra

namespace {
using pl::modmenu::ModuleBuilder;

class DreamsGVidra {
public:
  static DreamsGVidra &instance() { static DreamsGVidra m; return m; }
  DreamsGVidra() : mSelf(*ll::mod::NativeMod::current()) {}

  bool load() {
    gvidra::setLogFile(mSelf.getModDir() / "logs" / "dreamsgvidra.log");
    gvidra::logLine("DreamsGVidra 1.0.1 - GVidra (c) 2026 M4Lych, GPL-3.0");
    return true;
  }
  bool enable() {
    const auto dir = mSelf.getModDir();
    gvidra::extractBuiltin(dir);
    gvidra::setJavaVm(mSelf.getJavaVM());
    auto &s = gvidra::settings();
    s.safeMode = gvidra::startGuard(dir);
    gvidra::startLibrary(dir, mSelf.getId());  // loads config.json
    if (s.safeMode) {
      gvidra::logLine("safe mode: the last two starts did not finish");
      s.shader = false;
    } else {
      std::string pack;
      {
        std::lock_guard g(s.textLock);
        pack = s.pack;
      }
      gvidra::dlcApply(dir, pack, s.dlcNative);
      gvidra::applyViewDistance(gvidra::gameFolders(), s.viewChunks);
      gvidra::installOverrides(dir / "builtin" / "override", gvidra::activePack(), s.theme);
      dreams::installStateHooks();
    }
    if (!gvidra::installHooks()) {
      gvidra::logLine("render hook installation failed");
      gvidra::removeHooks();
      return true;
    }
    gvidra::startTouch();
    if (s.enabled && !gvidra::introClip().empty()) gvidra::beginIntro();
    gvidra::startPlayer(mSelf.getJavaVM());
    dreams::startMenu(mSelf.getJavaVM(), dir);
    registerModules();
    return true;
  }
  bool disable() {
    pl::modmenu::unregisterModule("dreams.menu");
    pl::modmenu::unregisterModule("dreams.transitions");
    dreams::stopMenu();
    gvidra::endIntro("mod disabled");
    gvidra::stopPlayer();
    gvidra::stopLibrary();
    gvidra::removeHooks();
    gvidra::removeOverrides();
    return true;
  }

private:
  void registerModules() {
    ModuleBuilder("dreams.menu", "Dreams Menu")
        .modId(mSelf.getId())
        .description("Solar system menu. Matikan lalu nyalakan untuk membukanya.")
        .defaultEnabled(true)
        .hideInHudEditor()
        .onToggle([](std::string_view, bool on) {
          dreams::setMenuEnabled(on);
          if (on) dreams::requestOpen();
        })
        .registerModule();
    ModuleBuilder("dreams.transitions", "World Transitions")
        .modId(mSelf.getId())
        .description("Animasi masuk dan keluar world")
        .defaultEnabled(true)
        .hideInHudEditor()
        .onToggle([](std::string_view, bool on) { dreams::setTransitions(on); })
        .registerModule();
  }
  ll::mod::NativeMod &mSelf;
};
}  // namespace

PL_REGISTER_MOD(DreamsGVidra, DreamsGVidra::instance())
