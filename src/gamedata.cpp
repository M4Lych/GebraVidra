#include "gamedata.hpp"
#include "common.hpp"
#include <algorithm>
#include <fstream>
#include <mutex>
namespace fs = std::filesystem;
namespace gvidra {
std::string packageName() {
  std::string s;
  std::getline(std::ifstream("/proc/self/cmdline"), s, '\0');
  s = s.substr(0, s.find(':'));
  return s.empty() ? "org.levimc.launcher" : s;
}
std::vector<fs::path> gameFolders() {
  static std::mutex lock;
  static std::vector<fs::path> found;
  std::lock_guard g(lock);
  if (!found.empty()) return found;
  const std::string pkg = packageName();
  const fs::path roots[] = {"/storage/emulated/0/Android/media/" + pkg,
                            "/storage/emulated/0/Android/data/" + pkg,
                            "/data/data/" + pkg,
                            "/storage/emulated/0/games"};
  for (const auto &root : roots) {
    int visited = 0;  // one budget per root, so a large first root cannot starve the rest
    std::error_code ec;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end && visited < 30000; it.increment(ec), ++visited) {
      std::error_code e;
      const auto name = it->path().filename().string();
      if (it->is_directory(e)) {
        for (const char *skip : {"cache", "code_cache", "mods", "minecraft_libs", "resource_packs",
                                 "behavior_packs", "minecraftWorlds", "assets", "skin_packs", "premium_cache"})
          if (name == skip) it.disable_recursion_pending();
        if (it.depth() > 8) it.disable_recursion_pending();
      } else if (name == "options.txt" && it->path().parent_path().filename() == "minecraftpe") {
        // X/minecraftpe/options.txt -> X. (GVidra 2.8 went one level too high here.)
        const fs::path game = it->path().parent_path().parent_path();
        if (std::find(found.begin(), found.end(), game) == found.end()) {
          found.push_back(game);
          logLine("game data: %s", game.c_str());
        }
      }
    }
  }
  if (found.empty()) logLine("no game data folder found yet");
  return found;
}
}
