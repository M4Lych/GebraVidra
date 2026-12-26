#include "cosmetics.hpp"
#include "common.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <map>
#include <fstream>

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

namespace gvidra {
const char *const kCategories[6] = {"head", "face", "chest", "back", "arms", "feet"};

namespace {
constexpr const char *kPackId = "6f0c3b52-8d0a-4b5e-9d5e-2f6a1c7e4a11";
std::recursive_mutex gLock;
fs::path gDir;
std::string gChosen[6];
std::vector<fs::path> gGames;  // every ".../games/com.mojang" found

Json readJson(const fs::path &p) {
  std::ifstream in(p);
  return in ? Json::parse(in, nullptr, false, true) : Json();
}
void writeText(const fs::path &p, const std::string &text) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::ofstream(p, std::ios::trunc | std::ios::binary) << text;
}

// Walks the launcher's own storage for ".../minecraftpe/options.txt".
void findGameFolders() {
  std::error_code ec;
  auto add = [&](const fs::path &p) {
    std::error_code e;
    for (auto &g : gGames)
      if (fs::equivalent(g, p, e)) return;
    gGames.push_back(p);
    logLine("game data: %s", p.c_str());
  };
  int visited = 0;
  for (const fs::path &root : {fs::path("/data/data/org.levimc.launcher"),
                               fs::path("/storage/emulated/0/Android/data/org.levimc.launcher"),
                               fs::path("/storage/emulated/0/Android/media/org.levimc.launcher"),
                               fs::path("/storage/emulated/0/games")}) {
    ec.clear();
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end && visited < 60000; it.increment(ec), ++visited) {
      std::error_code e;
      const auto name = it->path().filename().string();
      if (it->is_directory(e)) {
        for (const char *skip : {"cache", "code_cache", "mods", "minecraft_libs", "resource_packs",
                                 "behavior_packs", "minecraftWorlds", "assets", "skin_packs", "premium_cache"})
          if (name == skip) it.disable_recursion_pending();
        if (it.depth() > 8) it.disable_recursion_pending();
        if (name == "minecraftpe" && it->path().parent_path().filename() == "com.mojang")
          add(it->path().parent_path());
      } else if (name == "options.txt" && it->path().parent_path().filename() == "minecraftpe") {
        add(it->path().parent_path().parent_path());
      }
    }
  }
  if (gGames.empty()) {
    logLine("cosmetics: no game data folder found (%d entries searched)", visited);
    for (const char *root : {"/data/data/org.levimc.launcher", "/data/data/org.levimc.launcher/files",
                             "/storage/emulated/0/Android/data/org.levimc.launcher/files"}) {
      std::string names;
      ec.clear();
      for (fs::directory_iterator it(root, ec), end; !ec && it != end && names.size() < 400; it.increment(ec))
        names += it->path().filename().string() + " ";
      logLine("  %s: %s", root, names.c_str());
    }
  }
}

// 2.6 wrote a global resource pack; remove it so nothing is drawn twice.
void removeOldPack() {
  std::error_code ec;
  for (const auto &games : gGames) {
    fs::remove_all(games / "resource_packs" / "GVidraCosmetics", ec);
    const auto file = games / "minecraftpe" / "global_resource_packs.json";
    Json list = readJson(file);
    if (!list.is_array()) continue;
    Json next = Json::array();
    for (auto &e : list)
      if (!e.is_object() || e.value("pack_id", "") != kPackId) next.push_back(e);
    if (next.size() != list.size()) writeText(file, next.dump(2));
  }
}

struct Piece { std::string key, texture; Json bones; };

Json skeleton() {
  struct Bone { const char *name, *parent; double x, y; };
  static const Bone bones[] = {{"root", nullptr, 0, 0},       {"waist", "root", 0, 12},
                               {"body", "waist", 0, 24},      {"head", "body", 0, 24},
                               {"rightArm", "body", -5, 22},  {"leftArm", "body", 5, 22},
                               {"rightLeg", "root", -1.9, 12}, {"leftLeg", "root", 1.9, 12}};
  Json out = Json::array();
  for (const auto &b : bones) {
    Json j;
    j["name"] = b.name;
    if (b.parent) j["parent"] = b.parent;
    j["pivot"] = {b.x, b.y, 0.0};
    j["cubes"] = Json::array();
    out.push_back(j);
  }
  return out;
}

// One geometry per worn item and colour, textured with that colour's block.
std::vector<Piece> pieces() {
  std::vector<Piece> out;
  for (int c = 0; c < 6; ++c) {
    const auto name = chosenCosmetic(c);
    if (name.empty()) continue;
    const Json model = readJson(gDir / "cosmetics" / kCategories[c] / (name + ".json"));
    if (!model.is_object() || !model.contains("parts")) continue;
    std::map<std::string, Json> byColour;
    for (const auto &part : model["parts"]) {
      if (!part.is_object() || !part.contains("bone") || !part.contains("origin") || !part.contains("size")) continue;
      const std::string colour = part.value("color", "white");
      auto [it, fresh] = byColour.try_emplace(colour, skeleton());
      for (auto &bone : it->second)
        if (bone["name"] == part["bone"]) {
          Json cube;
          cube["origin"] = part["origin"];
          cube["size"] = part["size"];
          cube["uv"] = {0, 0};
          bone["cubes"].push_back(cube);
        }
    }
    for (auto &[colour, bones] : byColour)
      out.push_back({std::string("gv_") + kCategories[c] + "_" + colour,
                     colour == "gold" ? "textures/blocks/gold_block" : "textures/blocks/wool_colored_" + colour,
                     bones});
  }
  return out;
}

void saveChoice() {
  Json j = Json::object();
  for (int c = 0; c < 6; ++c) j[kCategories[c]] = gChosen[c];
  writeText(gDir / "config" / "cosmetics.json", j.dump(2));
}
}  // namespace

std::vector<std::string> cosmeticNames(int c) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::directory_iterator it(gDir / "cosmetics" / kCategories[c], ec), end; !ec && it != end; it.increment(ec))
    if (it->path().extension() == ".json") out.push_back(it->path().stem().string());
  std::sort(out.begin(), out.end());
  return out;
}
std::string chosenCosmetic(int c) {
  std::lock_guard g(gLock);
  return gChosen[c];
}
void chooseCosmetic(int c, const std::string &name) {
  std::lock_guard g(gLock);
  if (gChosen[c] == name) return;
  gChosen[c] = name;
  saveChoice();
}
void cycleCosmetic(int c) {
  const auto names = cosmeticNames(c);
  const auto now = chosenCosmetic(c);
  const auto it = std::find(names.begin(), names.end(), now);
  std::string next;
  if (it == names.end()) next = names.empty() ? "" : names.front();
  else if (it + 1 != names.end()) next = *(it + 1);
  chooseCosmetic(c, next);
}
std::vector<fs::path> gameFolders() {
  std::lock_guard g(gLock);
  return gGames;
}
bool anyCosmetic() { return !pieces().empty(); }

bool patchPlayerEntity(std::string &text) {
  const auto worn = pieces();
  if (worn.empty()) return false;
  Json j = Json::parse(text, nullptr, false, true);
  if (!j.is_object() || !j.contains("minecraft:client_entity")) return false;
  Json &d = j["minecraft:client_entity"]["description"];
  if (!d.contains("geometry") || !d.contains("textures") || !d.contains("render_controllers")) return false;
  for (const auto &p : worn) {
    d["geometry"][p.key] = "geometry.gvidra." + p.key;
    d["textures"][p.key] = p.texture;
    Json entry;
    entry["controller.render.gvidra." + p.key] =
        "query.is_local_player && !variable.is_first_person && !variable.map_face_icon";
    d["render_controllers"].push_back(entry);
  }
  text = j.dump();
  return true;
}

std::string cosmeticGeometry() {
  Json list = Json::array();
  for (const auto &p : pieces()) {
    Json geo, description;
    description["identifier"] = "geometry.gvidra." + p.key;
    description["texture_width"] = 64;
    description["texture_height"] = 64;
    description["visible_bounds_width"] = 3;
    description["visible_bounds_height"] = 3;
    description["visible_bounds_offset"] = {0, 1.5, 0};
    geo["description"] = description;
    geo["bones"] = p.bones;
    list.push_back(geo);
  }
  Json file;
  file["format_version"] = "1.12.0";
  file["minecraft:geometry"] = list;
  return file.dump();
}

std::string cosmeticControllers() {
  Json controllers = Json::object();
  for (const auto &p : pieces()) {
    Json c;
    c["geometry"] = "Geometry." + p.key;
    c["materials"] = Json::array({Json::object({{"*", "Material.default"}})});
    c["textures"] = Json::array({"Texture." + p.key});
    controllers["controller.render.gvidra." + p.key] = c;
  }
  Json file;
  file["format_version"] = "1.8.0";
  file["render_controllers"] = controllers;
  return file.dump();
}

void startCosmetics(const fs::path &modDir) {
  std::lock_guard g(gLock);
  gDir = modDir;
  const Json j = readJson(gDir / "config" / "cosmetics.json");
  if (j.is_object())
    for (int c = 0; c < 6; ++c)
      if (j.contains(kCategories[c]) && j[kCategories[c]].is_string()) gChosen[c] = j[kCategories[c]];
  findGameFolders();
  removeOldPack();
}
}  // namespace gvidra
