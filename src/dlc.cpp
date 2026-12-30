#include "dlc.hpp"
#include "common.hpp"
#include "gamedata.hpp"
#include <nlohmann/json.hpp>
#include <dlfcn.h>
#include <fstream>

namespace fs = std::filesystem;
using Json = nlohmann::json;
namespace gvidra {
namespace {
fs::path gActive;
const char *const kPacks[] = {"resource_packs", "behavior_packs", "skin_packs", "world_templates"};

std::string readFile(const fs::path &p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
Json readJson(const fs::path &p) { return Json::parse(readFile(p), nullptr, false, true); }

// Only folders we created ("dlc_" prefix) are ever removed. Worlds are never touched.
void removeInstalled(const fs::path &game) {
  std::error_code ec;
  std::set<std::string> gone;
  for (const char *kind : kPacks) {
    std::vector<fs::path> ours;
    for (fs::directory_iterator it(game / kind, ec), end; !ec && it != end; it.increment(ec))
      if (it->path().filename().string().rfind("dlc_", 0) == 0) ours.push_back(it->path());
    ec.clear();
    for (const auto &dir : ours) {
      const Json m = readJson(dir / "manifest.json");
      if (m.is_object() && m.contains("header") && m["header"].is_object())
        gone.insert(m["header"].value("uuid", ""));
      fs::remove_all(dir, ec);
    }
  }
  const auto file = game / "minecraftpe" / "global_resource_packs.json";
  const Json list = readJson(file);
  if (!list.is_array() || gone.empty()) return;
  Json keep = Json::array();
  for (const auto &e : list)
    if (!e.is_object() || !gone.count(e.value("pack_id", ""))) keep.push_back(e);
  std::ofstream(file, std::ios::trunc) << keep.dump(2);
}

void activate(const fs::path &game, const fs::path &pack) {
  const Json m = readJson(pack / "manifest.json");
  if (!m.is_object() || !m.contains("header") || !m["header"].is_object()) return;
  const auto &h = m["header"];
  if (!h.contains("uuid") || !h.contains("version")) return;
  const auto file = game / "minecraftpe" / "global_resource_packs.json";
  Json list = readJson(file);
  if (!list.is_array()) list = Json::array();
  for (const auto &e : list)
    if (e.is_object() && e.value("pack_id", "") == h.value("uuid", "")) return;
  list.insert(list.begin(), Json{{"pack_id", h["uuid"]}, {"version", h["version"]}});
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  std::ofstream(file, std::ios::trunc) << list.dump(2);
}

void loadNative(const fs::path &dlc, const fs::path &game) {
  std::error_code ec;
  const fs::path cache = "/data/data/" + packageName() + "/code_cache";
  for (fs::directory_iterator it(dlc / "native" / "arm64-v8a", ec), end; !ec && it != end; it.increment(ec)) {
    if (it->path().extension() != ".so") continue;
    // shared storage cannot execute code, so load a private copy
    const auto copy = cache / ("dlc_" + it->path().filename().string());
    std::error_code e;
    fs::copy_file(it->path(), copy, fs::copy_options::overwrite_existing, e);
    void *lib = e ? nullptr : dlopen(copy.c_str(), RTLD_NOW);
    auto init = lib ? reinterpret_cast<void (*)(const DreamsDlcApi *)>(dlsym(lib, "dreams_dlc_init")) : nullptr;
    if (!init) { logLine("native DLC %s not loaded", copy.c_str()); continue; }
    static std::string dlcDir, gameDir;
    dlcDir = dlc.string();
    gameDir = game.string();
    static DreamsDlcApi api;
    api = {1, dlcDir.c_str(), gameDir.c_str(), [](const char *msg) { logLine("[dlc] %s", msg); }};
    init(&api);
  }
}
}  // namespace

void dlcApply(const fs::path &modDir, const std::string &id, bool allowNative) {
  gActive = id.empty() ? fs::path() : modDir / "dlc" / id;
  const auto games = gameFolders();
  for (const auto &game : games) {
    removeInstalled(game);
    if (gActive.empty()) continue;
    std::error_code ec;
    auto copyInto = [&](const char *from, const char *to, const std::string &prefix) {
      for (fs::directory_iterator it(gActive / from, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_directory(ec)) continue;
        const auto target = game / to / (prefix + it->path().filename().string());
        std::error_code e;
        if (fs::exists(target, e)) continue;  // never overwrite the player's world
        fs::create_directories(target.parent_path(), e);
        fs::copy(it->path(), target, fs::copy_options::recursive, e);
        if (std::string(to) == "resource_packs") activate(game, target);
        logLine("dlc %s: %s", to, e ? e.message().c_str() : target.filename().c_str());
      }
      ec.clear();
    };
    for (const char *kind : kPacks) copyInto(kind, kind, "dlc_" + id + "_");
    copyInto("worlds", "minecraftWorlds", "dlc_" + id + "_");
    // servers.txt: one "Name|host:port" per line, appended once
    std::ifstream in(gActive / "servers.txt");
    const auto file = game / "minecraftpe" / "external_servers.txt";
    std::string known = readFile(file);
    int n = 900;
    for (std::string line; std::getline(in, line);) {
      const size_t bar = line.find('|');
      if (bar == std::string::npos) continue;
      const auto entry = ":" + line.substr(0, bar) + ":" + line.substr(bar + 1);
      if (known.find(entry) != std::string::npos) continue;
      std::ofstream(file, std::ios::app) << n++ << entry << ":0\n";
    }
  }
  if (!gActive.empty() && allowNative && !games.empty()) loadNative(gActive, games.front());
}

std::pair<std::string, std::string> dlcMenu() {
  if (gActive.empty()) return {};
  return {readFile(gActive / "menu" / "menu.css"), readFile(gActive / "menu" / "menu.js")};
}
std::string dlcStore() {
  const Json j = gActive.empty() ? Json() : readJson(gActive / "store.json");
  return j.is_object() ? j.dump() : "{}";
}
void saveDlcStore(const std::string &json) {
  if (!gActive.empty() && Json::accept(json)) std::ofstream(gActive / "store.json") << json;
}
}  // namespace gvidra
