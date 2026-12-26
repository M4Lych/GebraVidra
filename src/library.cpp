// Settings file, video library (playlist, import, delete) and Mod Menu pages.
#include "common.hpp"
#include "fco.hpp"
#include "cosmetics.hpp"
#include "platform.hpp"
#include "theme.hpp"

#include <nlohmann/json.hpp>
#include <pl/ModMenu.hpp>
#include <pl/ModMenuConfig.hpp>

#include <algorithm>
#include <cstdlib>
#include <dlfcn.h>
#include <fstream>

namespace fs = std::filesystem;
using pl::modmenu::ConfigType;
using pl::modmenu::ModuleBuilder;

// The launcher reads this struct directly. It must carry all three callbacks,
// otherwise it reads past the end of ours and crashes.
static_assert(sizeof(pl::modmenu::ModuleInfo) == 0x110, "SDK does not match the launcher");

namespace gvidra {

static_assert(sizeof(pl::modmenu::ModuleInfo) == 0x110, "SDK does not match the launcher");

namespace {
constexpr const char *kMain = "gvidra.background";
const char *const kLayoutNames[] = {"cover", "contain", "stretch"};
const char *const kShow[] = {"all", "videos", "photos"};

fs::path gDir, gConfig;
std::string gModId;
std::recursive_mutex gConfigLock;
fs::file_time_type gConfigTime;
std::atomic<int64_t> gStale{0};
std::vector<std::string> gListed;  // file names behind the menu's numbers

fs::path packDir() {
  std::lock_guard g(settings().textLock);
  return settings().pack.empty() ? fs::path() : gDir / "themes" / settings().pack;
}
// The theme pack's folder wins when it has something to show.
fs::path assetDir(const char *sub) {
  std::error_code ec;
  const auto pack = packDir();
  if (!pack.empty() && fs::exists(pack / "assets" / sub, ec)) return pack / "assets" / sub;
  return gDir / "assets" / sub;
}
fs::path videoDir() { return assetDir("video/menu"); }
fs::path imageDir() { return assetDir("image"); }
fs::path loadingFile() { return assetDir("video/loading.mp4"); }

std::string extensionOf(const fs::path &p) {
  auto e = p.extension().string();
  for (auto &c : e) c = char(tolower(static_cast<unsigned char>(c)));
  return e;
}
bool isVideo(const fs::path &p) {
  const auto e = extensionOf(p);
  return e == ".mp4" || e == ".webm" || e == ".mkv";
}
bool isPhoto(const fs::path &p) {
  const auto e = extensionOf(p);
  return e == ".jpg" || e == ".jpeg" || e == ".png";
}
std::vector<fs::path> library() {
  std::vector<fs::path> out;
  std::error_code ec;
  for (const auto &dir : {videoDir(), imageDir()}) {
    ec.clear();
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
      if (isVideo(it->path()) || isPhoto(it->path())) out.push_back(it->path());
  }
  std::sort(out.begin(), out.end(),
            [](const fs::path &a, const fs::path &b) { return a.filename() < b.filename(); });
  return out;
}

// Files from the old videos/ folder move to their new homes.
void migrateFolders() {
  std::error_code ec;
  for (fs::directory_iterator it(gDir / "videos", ec), end; !ec && it != end; it.increment(ec)) {
    const auto p = it->path();
    if (p.filename() == "aurora.mp4") continue;  // the old sample
    std::error_code move;
    if (isVideo(p)) fs::rename(p, videoDir() / p.filename(), move);
    else if (isPhoto(p)) fs::rename(p, imageDir() / p.filename(), move);
  }
}

void save() {
  std::lock_guard cfg(gConfigLock);
  Settings &s = settings();
  nlohmann::ordered_json j;
  {
    std::lock_guard g(s.textLock);
    j["GVidra"] = s.single;
    j["theme_pack"] = s.pack;
    j["queue"] = {{"selected", s.chosen}, {"sequence", s.order}, {"random", s.shuffle.load()}};
  }
  j["backdrop"] = {{"active", s.enabled.load()},
                   {"source", kShow[std::clamp(s.show.load(), 0, 2)]},
                   {"layout", kLayoutNames[std::clamp(s.fit.load(), 0, 2)]},
                   {"quality", targetHeight()},
                   {"magnify", s.zoom.load()},
                   {"tall", s.height.load()},
                   {"nudge_x", s.moveX.load()},
                   {"nudge_y", s.moveY.load()},
                   {"mirror", s.flip.load()},
                   {"shade", s.dim.load()},
                   {"tempo", s.speed.load()},
                   {"frame_cap", s.maxFps.load()},
                   {"photo_time", s.imageSeconds.load()}};
  j["audio"] = {{"menu", s.sound.load()}, {"loading", s.loadingSound.load()}, {"level", s.volume.load()}};
  j["loading"] = {{"active", s.loading.load()}};
  j["interface"] = {{"dungeon_theme", s.theme.load()}, {"tap_effect", s.tapEffect.load()},
                    {"new_layouts", s.layouts.load()}, {"embers", s.embers.load()}};
  j["shader"] = {{"world", s.shader.load()}, {"power", s.shaderPower.load()}, {"glow", s.glow.load()},
                 {"corners", s.vignette.load()}, {"crisp", s.crisp.load()}, {"mood", s.warmth.load()}};
  j["horizon"] = {{"no_fog", s.noFog.load()}, {"view_chunks", s.viewChunks.load()}};
  j["advanced"] = {{"decoder", s.cpuOnly ? "cpu" : "auto"}, {"debug", s.debug.load()}};
  std::ofstream(gConfig, std::ios::trunc) << j.dump(2) << '\n';
  std::error_code ec;
  gConfigTime = fs::last_write_time(gConfig, ec);
}

void load() {
  std::lock_guard cfg(gConfigLock);
  std::ifstream in(gConfig);
  if (!in) return;
  const auto j = nlohmann::json::parse(in, nullptr, false, true);
  if (!j.is_object()) return logLine("config.json is not valid JSON; keeping current settings");
  Settings &s = settings();
  auto find = [&](const char *group, const char *key) -> const nlohmann::json * {
    const auto g = j.find(group);
    if (g == j.end() || !g->is_object()) return nullptr;
    const auto v = g->find(key);
    return v == g->end() ? nullptr : &*v;
  };
  auto num = [&](const char *g, const char *k, double d) {
    auto v = find(g, k);
    return v && v->is_number() ? v->get<double>() : d;
  };
  auto flag = [&](const char *g, const char *k, bool d) {
    auto v = find(g, k);
    return v && v->is_boolean() ? v->get<bool>() : d;
  };
  auto text = [&](const char *g, const char *k) {
    auto v = find(g, k);
    return v && v->is_string() ? v->get<std::string>() : std::string();
  };
  std::vector<std::string> order;
  std::set<std::string> chosen;
  auto names = [&](const char *k, auto add) {
    auto v = find("queue", k);
    if (v && v->is_array())
      for (auto &n : *v)
        if (n.is_string()) add(n.get<std::string>());
  };
  names("sequence", [&](std::string n) { order.push_back(n); });
  names("selected", [&](std::string n) { chosen.insert(n); });
  const int show = text("backdrop", "source") == "videos" ? 1 : text("backdrop", "source") == "photos" ? 2 : 0;
  {
    std::lock_guard g(s.textLock);
    const std::string single = j.contains("GVidra") && j["GVidra"].is_string()
                                   ? j["GVidra"].get<std::string>() : "";
    if (single != s.single || order != s.order || chosen != s.chosen || show != s.show) ++s.revision;
    s.single = single;
    const std::string pack = j.contains("theme_pack") && j["theme_pack"].is_string()
                                 ? j["theme_pack"].get<std::string>() : "";
    if (pack != s.pack) ++s.revision;
    s.pack = pack.find('/') == std::string::npos && pack != ".." ? pack : "";
    s.order = std::move(order);
    s.chosen = std::move(chosen);
  }
  s.show = show;
  s.shuffle = flag("queue", "random", false);
  s.enabled = flag("backdrop", "active", true);
  const auto fit = text("backdrop", "layout");
  s.fit = fit == "contain" ? kFit : fit == "stretch" ? kStretch : kFill;
  const int q = int(num("backdrop", "quality", 720));
  s.resolution = q == 0 ? 3 : q <= 480 ? 0 : q <= 720 ? 1 : 2;
  s.zoom = int(num("backdrop", "magnify", 100));
  s.height = int(num("backdrop", "tall", 100));
  s.moveX = int(num("backdrop", "nudge_x", 0));
  s.moveY = int(num("backdrop", "nudge_y", 0));
  s.flip = flag("backdrop", "mirror", false);
  s.dim = int(num("backdrop", "shade", 15));
  s.speed = float(num("backdrop", "tempo", 1));
  s.maxFps = int(num("backdrop", "frame_cap", 60));
  s.imageSeconds = int(num("backdrop", "photo_time", 10));
  s.sound = flag("audio", "menu", false);
  s.loadingSound = flag("audio", "loading", true);
  s.volume = int(num("audio", "level", 50));
  s.loading = flag("loading", "active", true);
  s.theme = flag("interface", "dungeon_theme", true);
  s.tapEffect = int(num("interface", "tap_effect", 2));
  s.layouts = flag("interface", "new_layouts", true);
  s.embers = flag("interface", "embers", true);
  s.shader = flag("shader", "world", false);
  s.shaderPower = int(num("shader", "power", 80));
  s.glow = int(num("shader", "glow", 50));
  s.vignette = int(num("shader", "corners", 40));
  s.crisp = int(num("shader", "crisp", 30));
  s.warmth = int(num("shader", "mood", 50));
  s.noFog = flag("horizon", "no_fog", true);
  s.viewChunks = int(num("horizon", "view_chunks", 0));
  s.cpuOnly = text("advanced", "decoder") == "cpu";
  s.debug = flag("advanced", "debug", false);
}

// Menu numbers are positions in gListed, so any list format can be read.
std::vector<size_t> numbersIn(std::string_view text) {
  std::vector<size_t> out;
  size_t value = 0;
  bool inside = false;
  for (char c : std::string(text) + " ") {
    if (c >= '0' && c <= '9') { value = value * 10 + size_t(c - '0'); inside = true; }
    else if (inside) { out.push_back(value); value = 0; inside = false; }
  }
  return out;
}

// Every file in play order: saved order first, new files at the end.
std::vector<fs::path> ordered() {
  auto files = library();
  std::lock_guard g(settings().textLock);
  const auto &order = settings().order;
  auto rank = [&](const fs::path &p) {
    return std::find(order.begin(), order.end(), p.filename().string()) - order.begin();
  };
  std::stable_sort(files.begin(), files.end(),
                   [&](const fs::path &a, const fs::path &b) { return rank(a) < rank(b); });
  return files;
}

// The system file picker needs no storage permission. Looked up at run time so
// that a launcher without it still loads the mod.
using Picked = void (*)(bool, const char *, const char *, const char *, void *);
using Picker = bool (*)(const char *, Picked, void *);
Picker picker() {
  static const Picker p = [] {
    void *lib = dlopen("libpreloader.so", RTLD_NOW);
    return lib ? reinterpret_cast<Picker>(dlsym(lib, "PLRequestDocument")) : nullptr;
  }();
  return p;
}

void onPicked(bool ok, const char *path, const char *name, const char *error, void *kind) {
  if (!ok || !path) return logLine("import cancelled: %s", error ? error : "");
  const fs::path file = fs::path(name && *name ? name : path).filename();
  const int what = int(reinterpret_cast<intptr_t>(kind));  // 0 video, 1 photo, 2 loading, 3 theme
  if (what == 3) {
    auto id = file.stem().string();
    if (extensionOf(file) != ".zip" || id.empty() || id[0] == '.')
      return logLine("theme import needs a .zip file");
    if (importTheme(path, gDir, id)) gStale = nowMs();
    return;
  }
  if (what == 1 ? !isPhoto(file) : !isVideo(file))
    return logLine("import: %s is not a supported type", file.c_str());
  const fs::path to = what == 2 ? loadingFile() : (what == 1 ? imageDir() : videoDir()) / file;
  std::error_code ec;
  fs::copy_file(path, to, fs::copy_options::overwrite_existing, ec);
  logLine("import %s: %s", file.c_str(), ec ? ec.message().c_str() : "done");
  if (!ec && what != 2) {
    {
      std::lock_guard g(settings().textLock);
      if (!settings().chosen.empty()) settings().chosen.insert(file.string());
    }
    ++settings().revision;
    save();
  }
  gStale = nowMs();
}

void publishMenu() {
  using namespace pl::modmenu;
  Settings &s = settings();
  const auto files = ordered();
  std::lock_guard cfg(gConfigLock);
  for (auto &f : library())  // numbers stay stable, new files are appended
    if (std::find(gListed.begin(), gListed.end(), f.filename().string()) == gListed.end())
      gListed.push_back(f.filename().string());

  ConfigSchemaBuilder b;
  b.category("packs", "Theme packs").category("library", "Library").category("screen", "Background").category("sound", "Sound")
      .category("loading", "Loading").category("shader", "Shader").category("theme", "Interface").category("cosmetics", "Cosmetics").category("horizon", "Horizon")
      .defaultCategory("library");
  auto node = [&](const char *id, const char *tab, const char *title, ConfigControlTypeV2 type) {
    ConfigNodeV2 n;
    n.id = id;
    n.key = id;
    n.category = tab;
    n.title = title;
    n.type = type;
    return n;
  };
  auto value = [](ConfigNodeV2 &n, std::string v) {
    n.defaultValue = v;
    n.currentValue = std::move(v);
    n.hasCurrentValue = true;
  };
  auto slider = [&](const char *id, const char *tab, const char *title, int v, int lo, int hi,
                    const char *unit) {
    auto n = node(id, tab, title, ConfigControlTypeV2::SliderInt);
    value(n, std::to_string(v));
    n.minValue = std::to_string(lo);
    n.maxValue = std::to_string(hi);
    n.step = "1";
    n.unit = unit;
    b.node(n);
  };
  auto toggle = [&](const char *id, const char *tab, const char *title, bool v, const char *help = "") {
    auto n = node(id, tab, title, ConfigControlTypeV2::Toggle);
    n.description = help;
    value(n, v ? "true" : "false");
    b.node(n);
  };
  auto choice = [&](const char *id, const char *tab, const char *title,
                    std::initializer_list<const char *> labels, int selected) {
    auto n = node(id, tab, title, ConfigControlTypeV2::Choice);
    n.choiceStyle = ConfigChoiceStyleV2::Segmented;
    int i = 0;
    for (const char *label : labels) n.options.push_back({std::to_string(i++), label});
    value(n, std::to_string(selected));
    b.node(n);
  };
  auto button = [&](const char *id, const char *tab, const char *title) {
    b.node(node(id, tab, title, ConfigControlTypeV2::Button));
  };

  {
    auto n = node("pack", "packs", "Active theme pack", ConfigControlTypeV2::Choice);
    n.choiceStyle = ConfigChoiceStyleV2::Dropdown;
    n.description = "Videos change at once; menus and colours after a restart";
    n.options.push_back({"0", "Default (Dungeons)"});
    std::string active;
    {
      std::lock_guard g(s.textLock);
      active = s.pack;
    }
    int selected = 0, i = 1;
    for (const auto &name : listThemes(gDir)) {
      if (name == active) selected = i;
      n.options.push_back({std::to_string(i++), name});
    }
    value(n, std::to_string(selected));
    b.node(n);
    if (picker()) button("add_pack", "packs", "Install a theme pack (.zip)");
    button("discord", "packs", "Join the GVidra Discord");
    if (s.safeMode) {
      auto info = node("safe", "packs", "Safe mode is on", ConfigControlTypeV2::Info);
      info.description = "The last two starts did not finish, so theme, shader and loading video are off for now.";
      b.node(info);
    }
  }
  if (picker()) {
    button("add_video", "library", "Add a video");
    button("add_photo", "library", "Add a photo");
  }
  choice("show", "library", "Show", {"Everything", "Videos", "Photos"}, s.show);
  if (files.empty()) {
    auto info = node("empty", "library", "Nothing here yet", ConfigControlTypeV2::Info);
    info.description = "Videos: " + videoDir().string() + "\nPhotos: " + imageDir().string();
    b.node(info);
  } else {
    auto picks = node("picks", "library", "In the playlist", ConfigControlTypeV2::ToggleGroup);
    picks.key.clear();
    auto list = node("order", "library", "Play order", ConfigControlTypeV2::OrderedList);
    list.allowReorder = true;
    std::string current = "[";
    for (auto &f : files) {
      const auto name = f.filename().string();
      const size_t i = size_t(std::find(gListed.begin(), gListed.end(), name) - gListed.begin());
      if (i >= gListed.size() || picks.options.size() >= 40) continue;
      ConfigOptionV2 o;
      o.value = std::to_string(i);
      o.label = name;
      {
        std::lock_guard g(s.textLock);
        o.currentValue = s.chosen.count(name) ? "true" : "false";
      }
      o.hasCurrentValue = true;
      o.key = "v:" + o.value;
      picks.options.push_back(o);
      o.key.clear();
      list.options.push_back(o);
      current += (current.size() > 1 ? ",\"" : "\"") + o.value + "\"";
    }
    value(list, current + "]");
    b.node(picks);
    b.node(list);
    toggle("shuffle", "library", "Shuffle", s.shuffle);
  }
  slider("photo_time", "library", "Seconds per photo", s.imageSeconds, 3, 120, "s");

  choice("fit", "screen", "Layout", {"Fill", "Whole", "Stretch"}, s.fit);
  choice("resolution", "screen", "Quality", {"480p", "720p", "1080p", "Original"}, s.resolution);
  slider("zoom", "screen", "Zoom", s.zoom, 50, 200, "%");
  slider("height", "screen", "Height", s.height, 50, 150, "%");
  slider("move_x", "screen", "Move left / right", s.moveX, -100, 100, "");
  slider("move_y", "screen", "Move down / up", s.moveY, -100, 100, "");
  toggle("flip", "screen", "Mirror", s.flip);
  slider("dim", "screen", "Darken", s.dim, 0, 80, "%");
  slider("speed_percent", "screen", "Video speed", int(s.speed * 100), 25, 200, "%");
  slider("max_fps", "screen", "Video FPS limit", s.maxFps, 15, 60, "");
  button("reset", "screen", "Reset background settings");

  toggle("sound", "sound", "Menu video sound", s.sound);
  toggle("loading_sound", "sound", "Loading video sound", s.loadingSound);
  slider("volume", "sound", "Volume", s.volume, 0, 100, "%");

  toggle("loading", "loading", "Loading screen video", s.loading, "Plays to the end, then fades into the menu");
  if (picker()) button("add_loading", "loading", "Choose loading video");

  toggle("shader", "shader", "Dungeon light shader", s.shader, "Also colours the HUD and in-world menus");
  slider("power", "shader", "Strength", s.shaderPower, 0, 100, "%");
  slider("glow", "shader", "Glow", s.glow, 0, 100, "%");
  slider("warmth", "shader", "Warm light, cool shadow", s.warmth, 0, 100, "%");
  slider("vignette", "shader", "Dark corners", s.vignette, 0, 100, "%");
  slider("crisp", "shader", "Sharpness", s.crisp, 0, 100, "%");

  choice("tap_effect", "theme", "Tap animation", {"Off", "Menus", "Everywhere"}, s.tapEffect);
  toggle("layouts", "theme", "New screen layouts", s.layouts, "Crafting, inventory, play, loading and death screens. Restart to apply");
  toggle("embers", "theme", "Floating embers in menus", s.embers);
  toggle("theme", "theme", "Dungeons style menus", s.theme, "Restart the game to apply");

  {
    const FcoState fco = fcoState();
    auto info = node("fco_info", "theme", "ForceCloseOreUI", ConfigControlTypeV2::Info);
    info.description = fco.found
        ? std::to_string(fco.json) + " of " + std::to_string(fco.total) +
              " screens use the GVidra-styled JSON UI. Restart after changing."
        : "Not found. Install ForceCloseOreUI, start the game once, then reopen this menu.";
    b.node(info);
    if (fco.found) {
      button("fco_gvidra", "theme", "Use GVidra style on all screens");
      button("fco_ore", "theme", "Give Ore UI screens back");
    }
    static const char *const ids[6] = {"cos_head", "cos_face", "cos_chest", "cos_back", "cos_arms", "cos_feet"};
    static const char *const titles[6] = {"Head", "Face", "Chest", "Back", "Arms", "Feet"};
    for (int c = 0; c < 6; ++c) {
      auto n = node(ids[c], "cosmetics", titles[c], ConfigControlTypeV2::Choice);
      n.choiceStyle = ConfigChoiceStyleV2::Dropdown;
      n.options.push_back({"0", "None"});
      const auto names = cosmeticNames(c);
      int selected = 0;
      for (size_t i = 0; i < names.size(); ++i) {
        n.options.push_back({std::to_string(i + 1), names[i]});
        if (names[i] == chosenCosmetic(c)) selected = int(i + 1);
      }
      value(n, std::to_string(selected));
      b.node(n);
    }
    auto help = node("cos_info", "cosmetics", "How it works", ConfigControlTypeV2::Info);
    help.description = "Only you see these. Also in the pause menu. Restart the game to apply.";
    b.node(help);
  }
  toggle("no_fog", "horizon", "Remove distance fog", s.noFog, "Restart the game to apply");
  slider("view_chunks", "horizon", "Render distance (0 = game setting)", s.viewChunks, 0, 64, " chunks");
  {
    auto n = node("horizon_info", "horizon", "About render distance", ConfigControlTypeV2::Info);
    n.description = "Experimental: the game may cap it on your phone. Far chunks cost memory and FPS; "
                    "raise it a few steps at a time. Restart to apply.";
    b.node(n);
  }
  if (!setConfigSchemaJson(kMain, b.toJson())) logLine("mod menu layout was rejected");
}

void setOption(const std::string &key, const std::string &value) {
  Settings &s = settings();
  const bool flag = value == "true" || value == "1";
  const int n = int(std::strtod(value.c_str(), nullptr));
  auto pick = [](int what) {
    if (picker())
      picker()(what == 1 ? "image/*" : what == 3 ? "application/zip" : "video/*", onPicked, reinterpret_cast<void *>(intptr_t(what)));
  };
  if (key == "fco_gvidra" || key == "fco_ore") {
    fcoSetAll(key == "fco_ore");
    gStale = nowMs();
    return;
  }
  if (key.rfind("cos_", 0) == 0) {
    for (int c = 0; c < 6; ++c)
      if (key.substr(4) == kCategories[c]) {
        const auto names = cosmeticNames(c);
        chooseCosmetic(c, n > 0 && n <= int(names.size()) ? names[n - 1] : "");
      }
    gStale = nowMs();
    return;
  }
  if (key == "discord") return openLink("https://discord.gg/YJscqJknMZ");
  if (key == "add_pack") return pick(3);
  if (key == "pack") {
    const auto themes = listThemes(gDir);
    {
      std::lock_guard cfg(gConfigLock);
      std::lock_guard g(s.textLock);
      s.pack = n > 0 && n <= int(themes.size()) ? themes[n - 1] : "";
    }
    ++s.revision;
    save();
    gStale = nowMs();
    return;
  }
  if (key == "add_video") return pick(0);
  if (key == "add_photo") return pick(1);
  if (key == "add_loading") return pick(2);
  if (key.rfind("v:", 0) == 0 || key == "order") {
    std::lock_guard cfg(gConfigLock);
    std::lock_guard g(s.textLock);
    if (key == "order") {
      std::vector<std::string> order;
      for (size_t i : numbersIn(value))
        if (i < gListed.size()) order.push_back(gListed[i]);
      if (order.empty()) return;
      s.order = order;
    } else {
      const auto ids = numbersIn(std::string_view(key).substr(2));
      if (ids.empty() || ids[0] >= gListed.size()) return;
      if (flag) s.chosen.insert(gListed[ids[0]]);
      else s.chosen.erase(gListed[ids[0]]);
    }
    ++s.revision;
  }
  else if (key == "show") { s.show = n; ++s.revision; }
  else if (key == "shuffle") s.shuffle = flag;
  else if (key == "photo_time") s.imageSeconds = n;
  else if (key == "fit") s.fit = n;
  else if (key == "resolution") s.resolution = n;
  else if (key == "zoom") s.zoom = n;
  else if (key == "height") s.height = n;
  else if (key == "move_x") s.moveX = n;
  else if (key == "move_y") s.moveY = n;
  else if (key == "flip") s.flip = flag;
  else if (key == "dim") s.dim = n;
  else if (key == "speed_percent") s.speed = n / 100.f;
  else if (key == "max_fps") s.maxFps = n;
  else if (key == "sound") s.sound = flag;
  else if (key == "loading_sound") s.loadingSound = flag;
  else if (key == "volume") s.volume = n;
  else if (key == "loading") s.loading = flag;
  else if (key == "shader") s.shader = flag;
  else if (key == "power") s.shaderPower = n;
  else if (key == "glow") s.glow = n;
  else if (key == "warmth") s.warmth = n;
  else if (key == "vignette") s.vignette = n;
  else if (key == "crisp") s.crisp = n;
  else if (key == "theme") s.theme = flag;
  else if (key == "no_fog") s.noFog = flag;
  else if (key == "view_chunks") s.viewChunks = n;
  else if (key == "tap_effect") s.tapEffect = n;
  else if (key == "layouts") s.layouts = flag;
  else if (key == "embers") s.embers = flag;
  else if (key == "reset") {
    s.fit = kFill;
    s.resolution = 1;
    s.zoom = s.height = 100;
    s.moveX = s.moveY = 0;
    s.flip = false;
    s.dim = 15;
    s.speed = 1;
    s.maxFps = 60;
  }
  save();
  gStale = nowMs();
}

void registerMenu() {
  const bool ok = ModuleBuilder(kMain, "GVidra")
      .modId(gModId)
      .description("Menu backgrounds, Dungeons style and world shader")
      .defaultEnabled(settings().enabled)
      .hideInHudEditor()
      .onToggle([](std::string_view, bool on) { settings().enabled = on; save(); })
      .onConfigChanged([](std::string_view, std::string_view k, std::string_view v) {
        setOption(std::string(k), std::string(v));
      })
      .registerModule();
  logLine("mod menu registered=%d", ok);
  publishMenu();
}

}  // namespace

fs::path activePack() { return packDir(); }

fs::path introClip() {
  std::error_code ec;
  if (settings().safeMode || !settings().loading || !fs::is_regular_file(loadingFile(), ec)) return {};
  return loadingFile();
}

std::vector<fs::path> playlist() {
  Settings &s = settings();
  std::error_code ec;
  const auto files = ordered();
  std::lock_guard g(s.textLock);
  if (!s.single.empty()) {
    fs::path custom = s.single;
    if (custom.is_relative()) custom = gDir / custom;
    if (fs::is_regular_file(custom, ec)) return {custom};
    logLine("GVidra file not found: %s", custom.c_str());
  }
  std::vector<fs::path> usable, out;
  for (auto &f : files)
    if (s.show == kShowAll || (s.show == kShowVideos ? isVideo(f) : isPhoto(f))) usable.push_back(f);
  for (auto &f : usable)
    if (s.chosen.count(f.filename().string())) out.push_back(f);
  if (out.empty() && !usable.empty()) out.push_back(usable.front());
  return out;
}

void reloadConfigIfChanged() {
  static const int64_t started = nowMs();
  if (nowMs() - started > 40000) markHealthy();
  static std::atomic<int64_t> next{0};
  const int64_t now = nowMs();
  // refresh the menu once the person has stopped dragging
  if (const int64_t stale = gStale; stale && now - stale > 900) {
    gStale = 0;
    publishMenu();
  }
  if (now < next) return;
  next = now + 1000;
  std::error_code ec;
  const auto t = fs::last_write_time(gConfig, ec);
  std::lock_guard cfg(gConfigLock);
  if (ec || t == gConfigTime) return;
  gConfigTime = t;
  load();
  gStale = now;
  logLine("config.json reloaded");
}

void startLibrary(const fs::path &modDir, const std::string &modId) {
  gDir = modDir;
  gModId = modId;
  std::error_code ec;
  fs::create_directories(videoDir(), ec);
  fs::create_directories(imageDir(), ec);
  fs::create_directories(gDir / "config", ec);
  migrateFolders();
  gConfig = gDir / "config" / "config.json";
  gListed.clear();
  load();
  save();
  fcoLocate(gDir);
  registerMenu();
  {
    const FcoState fco = fcoState();
    logLine("ForceCloseOreUI config: %s (%d/%d JSON)", fco.found ? "found" : "not found", fco.json, fco.total);
  }
  logLine("assets: %s (%zu files)", (gDir / "assets").c_str(), library().size());
}

void stopLibrary() { pl::modmenu::unregisterModule(kMain); }

}  // namespace gvidra
