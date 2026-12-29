#include "gamefiles.hpp"
#include "common.hpp"

namespace fs = std::filesystem;

namespace gvidra {

std::vector<fs::path> gameFolders() {
  // Re-scan when the menu opens: isolated profiles or storage permissions may
  // become available after the first title-screen pass.
  std::vector<fs::path> found;
  const fs::path media = "/storage/emulated/0/Android/media/org.levimc.launcher/minecraft";
  std::error_code ec;
  auto add = [&](const fs::path &p) {
    std::error_code e;
    if (!fs::is_directory(p / "minecraftpe", e)) return;
    for (const auto &g : found) {
      e.clear();
      if (fs::equivalent(g, p, e) && !e) return;
    }
    found.push_back(p);
    logLine("game data: %s", p.c_str());
  };
  // Current LeviLauncher layout: _shared plus one folder per installed version.
  // Both shared and isolated instances can use internal or external content storage.
  add(media);
  for (fs::directory_iterator it(media, ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->is_directory(ec)) { ec.clear(); continue; }
    const fs::path instance = it->path();
    add(instance);
    add(instance / "internal" / "games" / "com.mojang");
    add(instance / "external" / "games" / "com.mojang");
    add(instance / "games" / "com.mojang");
  }
  // Legacy shared-storage locations used by earlier launcher storage profiles.
  add("/storage/emulated/0/games/com.mojang");
  add("/storage/emulated/0/Android/data/org.levimc.launcher/files/games/com.mojang");
  // In legacy internal mode, LauncherStorage used Context.getDataDir()/games/com.mojang.
  // The native module runs in the launcher process, so these app-private paths are readable.
  add("/data/user/0/org.levimc.launcher/games/com.mojang");
  add("/data/data/org.levimc.launcher/games/com.mojang");
  if (found.empty()) logLine("game data folder not found under %s", media.c_str());
  return found;
}

}  // namespace gvidra
