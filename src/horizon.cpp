#include "horizon.hpp"
#include "common.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

namespace gvidra {

bool clearFog(std::string &text) {
  auto j = Json::parse(text, nullptr, false, true);
  if (!j.is_object() || !j.contains("minecraft:fog_settings")) return false;
  Json &settings = j["minecraft:fog_settings"];
  Json &distance = settings["distance"];
  for (const char *medium : {"air", "weather"}) {
    const bool had = distance.contains(medium) && distance[medium].contains("fog_color");
    Json far;
    far["fog_start"] = 100000.0;  // blocks, far past anything drawn
    far["fog_end"] = 100001.0;
    far["fog_color"] = had ? distance[medium]["fog_color"] : Json("#ABD2FF");
    far["render_distance_type"] = "fixed";
    distance[medium] = far;
  }
  // Vibrant Visuals haze
  if (settings.contains("volumetric") && settings["volumetric"].contains("density")) {
    Json &density = settings["volumetric"]["density"];
    for (const char *medium : {"air", "weather"})
      if (density.contains(medium)) density[medium]["max_density"] = 0.0;
  }
  text = j.dump();
  return true;
}

void applyViewDistance(const std::vector<fs::path> &games, int chunks) {
  if (chunks <= 0) return logLine("view distance: left to the game (Horizon slider is 0)");
  if (games.empty()) return logLine("view distance: no game folder, nothing changed");
  const std::string key = "gfx_viewdistance:";
  const std::string wanted = key + std::to_string(std::clamp(chunks, 5, 96) * 16);
  for (const auto &game : games) {
    const auto file = game / "minecraftpe" / "options.txt";
    std::ifstream in(file);
    if (!in) { logLine("view distance: cannot open %s", file.c_str()); continue; }
    std::string out, before;
    for (std::string line; std::getline(in, line);) {
      if (line.rfind(key, 0) == 0) {
        before = line.substr(key.size());
        line = wanted;
      }
      out += line + '\n';
    }
    in.close();
    if (before.empty()) out += wanted + '\n';
    std::error_code ec;
    fs::copy_file(file, file.string() + ".before-gvidra", fs::copy_options::skip_existing, ec);
    std::ofstream(file, std::ios::trunc) << out;
    logLine("view distance: %s blocks -> %s", before.c_str(), wanted.substr(key.size()).c_str());
  }
}

}  // namespace gvidra
