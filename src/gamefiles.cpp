#include "gamefiles.hpp"
#include "common.hpp"

namespace fs = std::filesystem;

namespace gvidra {

std::vector<fs::path> gameFolders() {
  static std::vector<fs::path> found;
  static bool searched = false;
  if (searched) return found;
  searched = true;
  const fs::path media = "/storage/emulated/0/Android/media/org.levimc.launcher/minecraft";
  std::error_code ec;
  auto add = [&](const fs::path &p) {
    std::error_code e;
    if (!fs::is_directory(p / "minecraftpe", e)) return;
    for (auto &g : found)
      if (fs::equivalent(g, p, e)) return;
    found.push_back(p);
    logLine("game data: %s", p.c_str());
  };
  // "_shared" or one folder per installed version, each with internal/external storage
  for (fs::directory_iterator it(media, ec), end; !ec && it != end; it.increment(ec)) {
    add(it->path() / "internal" / "games" / "com.mojang");
    add(it->path() / "external" / "games" / "com.mojang");
    add(it->path() / "games" / "com.mojang");
  }
  add("/storage/emulated/0/games/com.mojang");
  if (found.empty()) logLine("game data folder not found under %s", media.c_str());
  return found;
}

}  // namespace gvidra
