#pragma once
#include <jni.h>
#include <media/NdkImageReader.h>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace gvidra {

enum FitMode { kFill, kFit, kStretch };
enum ShowMode { kShowAll, kShowVideos, kShowPhotos };

struct Settings {
  // background
  std::atomic<bool> enabled{true}, shuffle{false}, flip{false};
  std::atomic<int> fit{kFill}, zoom{100}, height{100}, moveX{0}, moveY{0};
  std::atomic<int> resolution{1};  // 0=480p 1=720p 2=1080p 3=source
  std::atomic<int> dim{15}, maxFps{60}, imageSeconds{10}, show{kShowAll};
  std::atomic<float> speed{1.0f};
  // audio and loading screen
  std::atomic<bool> sound{false}, loading{true};  // loading: the opening animation
  std::atomic<int> volume{50};
  // interface theme
  std::atomic<bool> theme{true};
  // world shader
  std::atomic<bool> shader{false};
  std::atomic<int> shaderPower{80}, glow{50}, vignette{40}, crisp{30}, warmth{50};
  std::atomic<int> tapEffect{2};  // 0 off, 1 menus, 2 everywhere
  std::atomic<bool> layouts{true}, embers{true};
  std::atomic<bool> space{true}, planetCube{false};  // world picker
  std::atomic<bool> noFog{true};
  std::atomic<int> viewChunks{0};  // 0 = keep the game's own setting
  // technical
  std::atomic<bool> debug{false}, cpuOnly{false};
  std::atomic<uint32_t> revision{0};  // bumps when the playlist changes
  std::mutex textLock;
  std::string dreams = "{}";        // Dreams menu options (JSON)
  std::string single;              // config key "GVidra": show only this file
  std::string pack;                // active theme pack, "" = default
  std::atomic<bool> safeMode{false};
  std::vector<std::string> order;  // every known file, in play order
  std::set<std::string> chosen;    // the ones that are switched on
};
Settings &settings();
inline int targetHeight() {
  const int v = settings().resolution;
  return v <= 0 ? 480 : v == 1 ? 720 : v == 2 ? 1080 : 0;
}

// Hand-over from the decoder thread to the render thread.
struct Frame {
  std::mutex lock;
  uint64_t serial = 0;
  bool gpu = false;
  int width = 0, height = 0, rotation = 0;
  std::vector<uint8_t> rgba;                                          // CPU path and photos
  AImage *pending = nullptr, *current = nullptr, *previous = nullptr;  // GPU path
};
Frame &frame();
extern std::atomic<bool> gpuBroken;

int64_t nowMs();
void logLine(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void setLogFile(const std::filesystem::path &path);
void reloadConfigIfChanged();
void startLibrary(const std::filesystem::path &modDir, const std::string &modId);
void stopLibrary();
std::vector<std::filesystem::path> playlist();
std::filesystem::path activePack();

bool installOverrides(const std::filesystem::path &folder, const std::filesystem::path &pack, bool theme);
void removeOverrides();
bool installHooks();
void removeHooks();
bool menuVisible();
void applyShader(int width, int height);
void resetShader();
void drawEffects(int width, int height, bool menuOnScreen);

void startPlayer(JavaVM *vm);
void stopPlayer();

}  // namespace gvidra
