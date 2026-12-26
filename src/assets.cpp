// Serves files from the mod's override/ folder in place of the matching
// vanilla resource pack assets, so no separate .mcpack is needed.
#include "common.hpp"
#include "theme.hpp"
#include "horizon.hpp"
#include "cosmetics.hpp"

#include <android/asset_manager.h>
#include <nlohmann/json.hpp>
#include <dlfcn.h>
#include <pl/memory/Hook.hpp>
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

#include <algorithm>
#include <functional>
#include <vector>
#include <cmath>
#include <vector>
#include <cstring>
#include <fstream>
#include <memory>

namespace fs = std::filesystem;

namespace gvidra {
namespace {

using Data = std::shared_ptr<const std::string>;
struct Open { Data data; off64_t pos = 0; };
std::map<std::string, Data> gFiles;  // "resource_packs/vanilla/<relative>"
std::map<AAsset *, Open> gOpen;
std::map<std::string, Data, std::less<>> gArchives;  // patched once
std::mutex gLock;

decltype(&AAssetManager_open) oOpen;
decltype(&AAsset_read) oRead;
decltype(&AAsset_seek) oSeek;
decltype(&AAsset_seek64) oSeek64;
decltype(&AAsset_getLength) oLen;
decltype(&AAsset_getLength64) oLen64;
decltype(&AAsset_getRemainingLength) oRem;
decltype(&AAsset_getRemainingLength64) oRem64;
decltype(&AAsset_getBuffer) oBuffer;
decltype(&AAsset_openFileDescriptor) oFd;
decltype(&AAsset_openFileDescriptor64) oFd64;
decltype(&AAsset_close) oClose;

std::map<std::string, std::string> gUi;  // by path below ui/
Palette gPalette;

// Comments and trailing commas are legal in game JSON but not for the parser.
std::string plain(std::string_view in) {
  std::string out;
  for (size_t i = 0; i < in.size(); ++i) {
    const char c = in[i];
    if (c == '"') {
      size_t j = i + 1;
      while (j < in.size() && in[j] != '"') j += in[j] == '\\' ? 2 : 1;
      out.append(in.substr(i, j - i + 1));
      i = j;
    } else if (c == '/' && i + 1 < in.size() && in[i + 1] == '/') {
      while (i + 1 < in.size() && in[i + 1] != '\n') ++i;
    } else if (c == '/' && i + 1 < in.size() && in[i + 1] == '*') {
      const auto end = in.find("*/", i + 2);
      i = end == std::string_view::npos ? in.size() : end + 1;
    } else {
      if (c == '}' || c == ']') {
        size_t k = out.find_last_not_of(" \t\r\n");
        if (k != std::string::npos && out[k] == ',') out.erase(k, 1);
      }
      out += c;
    }
  }
  return out;
}

// Our elements replace the game's; elements only the game has are kept.
std::string merge(std::string_view game, const std::string &ours) {
  auto base = nlohmann::ordered_json::parse(plain(game), nullptr, false, true);
  const auto top = nlohmann::ordered_json::parse(plain(ours), nullptr, false, true);
  // unreadable: keep the game's file, a partial one must never replace it
  if (!base.is_object() || !top.is_object()) return std::string(game);
  auto stem = [](const std::string &k) { return k.substr(0, k.find('@')); };
  for (auto &[key, value] : top.items()) {
    std::vector<std::string> old;
    for (auto &[k, v] : base.items())
      if (k != key && stem(k) == stem(key)) old.push_back(k);
    for (auto &k : old) base.erase(k);
    base[key] = value;
  }
  return base.dump();
}

// A tiny dot in the pause screen's corner tells the renderer the menu is open.
std::string addPauseMarker(const std::string &text) {
  auto j = nlohmann::ordered_json::parse(plain(text), nullptr, false, true);
  if (!j.is_object()) return text;
  const nlohmann::ordered_json colour = {19 / 255.0, 201 / 255.0, 87 / 255.0, 1.0};
  for (auto &[key, value] : j.items())
    if (key.substr(0, key.find('@')) == "pause_screen_content" && value.contains("controls")) {
      value["controls"].push_back({{"gv_marker",
          {{"type", "custom"}, {"renderer", "gradient_renderer"}, {"color1", colour}, {"color2", colour},
           {"size", {4, 4}}, {"anchor_from", "top_left"}, {"anchor_to", "top_left"}, {"layer", 60}}}});
      return j.dump();
    }
  return text;
}

uint32_t u32(const char *p) { uint32_t v; memcpy(&v, p, 4); return v; }
void put32(std::string &s, size_t at, uint32_t v) { memcpy(s.data() + at, &v, 4); }

// Rewrites a .brarchive: 16 byte header, 256 byte entries, then the contents.
// Rewrites chosen entries of a .brarchive and can add new ones.
using Edit = std::function<bool(const std::string &, std::string &)>;
Data editArchive(std::string_view in, const Edit &edit,
                 const std::vector<std::pair<std::string, std::string>> &extra) {
  uint64_t magic = 0;
  if (in.size() < 16) return nullptr;
  memcpy(&magic, in.data(), 8);
  const uint32_t count = u32(in.data() + 8);
  const size_t base = 16 + size_t(count) * 256;
  if (magic != 0x267052A0B125277DULL || u32(in.data() + 12) != 1 || count > 100000 || base > in.size())
    return nullptr;
  std::vector<std::pair<std::string, std::string>> entries;
  int changed = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const size_t at = 16 + size_t(i) * 256;
    const std::string name(in.data() + at + 1, std::min<size_t>(static_cast<uint8_t>(in[at]), 247));
    const uint32_t off = u32(in.data() + at + 248), len = u32(in.data() + at + 252);
    if (size_t(off) + len > in.size() - base) return nullptr;
    std::string content(in.substr(base + off, len));
    if (edit && len && edit(name, content)) ++changed;
    entries.emplace_back(name, std::move(content));
  }
  for (const auto &e : extra) {
    auto at = std::find_if(entries.begin(), entries.end(), [&](const auto &x) { return x.first > e.first; });
    entries.insert(at, e);
    ++changed;
  }
  if (!changed) return nullptr;
  std::string head(16 + entries.size() * 256, '\0'), body;
  memcpy(head.data(), in.data(), 16);
  put32(head, 8, uint32_t(entries.size()));
  for (size_t i = 0; i < entries.size(); ++i) {
    const size_t at = 16 + i * 256;
    head[at] = char(entries[i].first.size());
    memcpy(head.data() + at + 1, entries[i].first.data(), entries[i].first.size());
    put32(head, at + 248, uint32_t(body.size()));
    put32(head, at + 252, uint32_t(entries[i].second.size()));
    body += entries[i].second;
  }
  return std::make_shared<const std::string>(head + body);
}

Data patchArchive(std::string_view in, const std::string &folder, bool fog = false) {
  return editArchive(in, [&](const std::string &name, std::string &content) {
    if (fog) return clearFog(content);
    auto it = gUi.find(folder + name);
    if (it == gUi.end()) it = gUi.find(name);
    if (it == gUi.end()) return false;
    content = merge(content, it->second);
    if (name == "pause_screen.json") { content = addPauseMarker(content); logLine("pause marker added"); }
    logLine("archive entry replaced: %s", name.c_str());
    return true;
  }, {});
}

// Is this asset really in the game package?
bool exists(AAssetManager *m, const std::string &path) {
  AAsset *a = oOpen(m, path.c_str(), AASSET_MODE_UNKNOWN);
  if (a) oClose(a);
  return a != nullptr;
}

// The player model, its geometry and its render controllers live in three
// archives. Each gets its part; nothing is touched unless all three exist.
Data patchCosmetics(AAssetManager *m, std::string_view path, std::string_view bytes) {
  const auto root = path.find("resource_packs/");
  if (root == std::string_view::npos) return nullptr;
  const std::string base = std::string(path.substr(0, root)) + "resource_packs/vanilla/__brarchive/";
  const bool geometry = path.ends_with("/vanilla/__brarchive/models/entity.brarchive");
  const bool controllers = path.ends_with("/vanilla/__brarchive/render_controllers.brarchive");
  Data out;
  if (geometry) {
    out = editArchive(bytes, {}, {{"gvidra_cosmetics.geo.json", cosmeticGeometry()}});
  } else if (controllers) {
    out = editArchive(bytes, {}, {{"gvidra_cosmetics.render_controllers.json", cosmeticControllers()}});
  } else {
    if (!exists(m, base + "models/entity.brarchive") || !exists(m, base + "render_controllers.brarchive")) {
      logLine("cosmetics skipped: model archives not found under %s", base.c_str());
      return nullptr;
    }
    out = editArchive(bytes, [](const std::string &name, std::string &content) {
      return name == "player.entity.json" && patchPlayerEntity(content);
    }, {});
  }
  if (out) logLine("cosmetics added: %s", std::string(path).c_str());
  return out;
}

Open *find(AAsset *a) {
  auto it = gOpen.find(a);
  return it == gOpen.end() ? nullptr : &it->second;
}

AAsset *open(AAssetManager *m, const char *name, int mode) {
  AAsset *a = oOpen(m, name, mode);
  if (!a || !name) return a;
  const std::string_view path(name);
  if (path.ends_with(".brarchive") && path.find("resource_packs/vanilla") != std::string_view::npos &&
      (path.ends_with("__brarchive/ui.brarchive") ||
       path.find("__brarchive/ui/") != std::string_view::npos)) {
    // ui.brarchive holds top-level files; a subfolder archive is named after it
    auto stem = path.substr(path.rfind('/') + 1);
    stem.remove_suffix(10);
    const std::string folder = stem == "ui" ? "" : std::string(stem) + "/";
    {
      std::lock_guard g(gLock);
      if (auto it = gArchives.find(path); it != gArchives.end()) {
        if (it->second) gOpen[a] = {it->second, 0};
        return a;
      }
    }
    logLine("ui archive %s", name);
    const auto *bytes = static_cast<const char *>(oBuffer(a));
    const off_t size = oLen(a);
    if (bytes && size > 0) {
      Data patched = patchArchive({bytes, size_t(size)}, folder);
      std::lock_guard g(gLock);
      gArchives[std::string(path)] = patched;
      if (patched) {
        gOpen[a] = {patched, 0};
        return a;
      }
    }
  }
  if (settings().noFog && path.find("resource_packs/vanilla") != std::string_view::npos &&
      path.find("fogs") != std::string_view::npos) {
    const bool archive = path.ends_with(".brarchive");
    if (archive || path.ends_with(".json")) {
      std::lock_guard g(gLock);
      auto it = gArchives.find(path);
      if (it == gArchives.end()) {
        const auto *bytes = static_cast<const char *>(oBuffer(a));
        const off_t size = oLen(a);
        Data patched;
        if (bytes && size > 0) {
          if (archive) {
            patched = patchArchive({bytes, size_t(size)}, "", true);
          } else {
            std::string text(bytes, size_t(size));
            if (clearFog(text)) patched = std::make_shared<const std::string>(std::move(text));
          }
        }
        logLine("fog %s: %s", patched ? "removed" : "unchanged", name);
        it = gArchives.emplace(std::string(path), patched).first;
      }
      if (it->second) gOpen[a] = {it->second, 0};
      return a;
    }
  }
  const bool entityArchive = path.ends_with("__brarchive/entity.brarchive") ||
      path.ends_with("/vanilla/__brarchive/models/entity.brarchive") ||
      path.ends_with("/vanilla/__brarchive/render_controllers.brarchive");
  if (entityArchive && !settings().safeMode && anyCosmetic()) {
    std::lock_guard g(gLock);
    auto it = gArchives.find(path);
    if (it == gArchives.end()) {
      const auto *bytes = static_cast<const char *>(oBuffer(a));
      const off_t size = oLen(a);
      Data patched;
      if (bytes && size > 0) patched = patchCosmetics(m, path, {bytes, size_t(size)});
      it = gArchives.emplace(std::string(path), patched).first;
    }
    if (it->second) gOpen[a] = {it->second, 0};
    return a;
  }
  Data replacement;
  for (auto &[suffix, data] : gFiles)
    if (path.ends_with(suffix)) {
      replacement = data;
      if (path.ends_with(".json")) {  // loose UI files are merged, never cut down
        const auto *bytes = static_cast<const char *>(oBuffer(a));
        const off_t size = oLen(a);
        if (bytes && size > 0)
          replacement = std::make_shared<const std::string>(merge({bytes, size_t(size)}, *data));
      }
      logLine("replaced %s", name);
      break;
    }
  if (replacement) {
    std::lock_guard g(gLock);
    gOpen[a] = {replacement, 0};
  }
  return a;
}
off64_t move(Open &o, off64_t off, int whence) {
  const off64_t size = off64_t(o.data->size());
  const off64_t to = off + (whence == SEEK_SET ? 0 : whence == SEEK_CUR ? o.pos : size);
  if (to < 0 || to > size) return -1;
  return o.pos = to;
}
#define OURS(a) std::unique_lock g(gLock); if (Open *o = find(a))
#define PASS(call) g.unlock(); return call
int read(AAsset *a, void *buf, size_t n) {
  OURS(a) {
    n = std::min(n, o->data->size() - size_t(o->pos));
    memcpy(buf, o->data->data() + o->pos, n);
    o->pos += off64_t(n);
    return int(n);
  }
  PASS(oRead(a, buf, n));
}
off_t seek(AAsset *a, off_t off, int w) { OURS(a) return off_t(move(*o, off, w)); PASS(oSeek(a, off, w)); }
off64_t seek64(AAsset *a, off64_t off, int w) { OURS(a) return move(*o, off, w); PASS(oSeek64(a, off, w)); }
off_t len(AAsset *a) { OURS(a) return off_t(o->data->size()); PASS(oLen(a)); }
off64_t len64(AAsset *a) { OURS(a) return off64_t(o->data->size()); PASS(oLen64(a)); }
off_t rem(AAsset *a) { OURS(a) return off_t(o->data->size() - o->pos); PASS(oRem(a)); }
off64_t rem64(AAsset *a) { OURS(a) return off64_t(o->data->size() - o->pos); PASS(oRem64(a)); }
const void *buffer(AAsset *a) { OURS(a) return o->data->data(); PASS(oBuffer(a)); }
// refusing the descriptor makes the game fall back to reading
int fd(AAsset *a, off_t *s, off_t *l) { OURS(a) { (void)o; return -1; } PASS(oFd(a, s, l)); }
int fd64(AAsset *a, off64_t *s, off64_t *l) { OURS(a) { (void)o; return -1; } PASS(oFd64(a, s, l)); }
void close(AAsset *a) {
  {
    std::lock_guard g(gLock);
    gOpen.erase(a);
  }
  oClose(a);
}

std::vector<std::pair<void *, void *>> gHooks;

bool add(void *lib, const char *name, void *detour, void **original) {
  void *target = dlsym(lib, name);
  if (!target) return false;
  for (auto &h : gHooks)
    if (h.first == target) return true;  // alias of an already hooked function
  if (pl::memory::hook(target, detour, original) != 0) {
    logLine("could not hook %s", name);
    return false;
  }
  gHooks.emplace_back(target, detour);
  return true;
}

}  // namespace

namespace {
void readFolder(const fs::path &folder) {
  std::error_code ec;
  for (fs::recursive_directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->is_regular_file(ec)) continue;
    std::ifstream in(it->path(), std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)), {});
    const auto rel = fs::relative(it->path(), folder, ec).generic_string();
    if (rel.rfind("ui/", 0) == 0 && it->path().extension() == ".json") {
      auto &slot = gUi[rel.substr(3)];  // for archived copies
      slot = slot.empty() ? bytes : merge(slot, bytes);
    }
    auto &file = gFiles["resource_packs/vanilla/" + rel];
    if (file && it->path().extension() == ".json") bytes = merge(*file, bytes);
    file = std::make_shared<const std::string>(std::move(bytes));
  }
}
// A pack's palette takes the place of the default surface colours.
void recolour(nlohmann::ordered_json &j) {
  static const float base[3][3] = {{0.11f, 0.13f, 0.20f}, {0.16f, 0.17f, 0.25f}, {0.25f, 0.28f, 0.38f}};
  if (j.is_object()) {
    auto c = j.find("color");
    if (c != j.end() && c->is_array() && c->size() == 3 && (*c)[0].is_number())
      for (int k = 0; k < 3; ++k)
        if (std::fabs((*c)[0].get<float>() - base[k][0]) < 0.001f &&
            std::fabs((*c)[2].get<float>() - base[k][2]) < 0.001f) {
          const auto &p = gPalette.rgb[k + 1];
          *c = {p[0] / 198.f, p[1] / 198.f, p[2] / 198.f};
          break;
        }
  }
  if (j.is_structured())
    for (auto &child : j) recolour(child);
}
void recolour(std::string &text) {
  auto j = nlohmann::ordered_json::parse(plain(text), nullptr, false, true);
  if (j.is_discarded()) return;
  recolour(j);
  text = j.dump();
}
}  // namespace

bool installOverrides(const fs::path &folder, const fs::path &pack, bool theme) {
  gPalette = loadPalette(pack);
  if (theme) {
    readFolder(folder);
    if (settings().layouts) readFolder(folder.parent_path() / "layouts");
    std::error_code paletteCheck;
    gUi.emplace("pause_screen.json", "{}");  // so the marker is added even without an override
    if (!pack.empty()) {
      readFolder(pack / "override");
      if (fs::exists(pack / "theme.json", paletteCheck)) {
        for (auto &[name, text] : gUi) recolour(text);
        for (auto &[name, data] : gFiles)
          if (name.ends_with(".json")) {
            std::string text = *data;
            recolour(text);
            data = std::make_shared<const std::string>(std::move(text));
          }
      }
    }
  }
  void *lib = dlopen("libandroid.so", RTLD_NOW);
  if (!lib) return false;
#define HOOK(n, fn, orig) add(lib, n, reinterpret_cast<void *>(&fn), reinterpret_cast<void **>(&orig))
  // Everything that reports size or content must be hooked, or none of it:
  // the open hook goes in last and only then are files actually replaced.
  bool ok = HOOK("AAsset_read", read, oRead) && HOOK("AAsset_close", close, oClose) &&
            HOOK("AAsset_getLength", len, oLen) && HOOK("AAsset_getLength64", len64, oLen64) &&
            HOOK("AAsset_getBuffer", buffer, oBuffer) && HOOK("AAsset_seek", seek, oSeek) &&
            HOOK("AAsset_seek64", seek64, oSeek64) &&
            HOOK("AAsset_getRemainingLength", rem, oRem) &&
            HOOK("AAsset_getRemainingLength64", rem64, oRem64) &&
            HOOK("AAsset_openFileDescriptor", fd, oFd) &&
            HOOK("AAsset_openFileDescriptor64", fd64, oFd64) &&
            HOOK("AAssetManager_open", open, oOpen);
  logLine("ui override: %zu files, hooks ok=%d", gFiles.size(), ok);
  if (!ok) removeOverrides();
  return ok;
}

void removeOverrides() {
  for (auto &h : gHooks) pl::memory::unhook(h.first, h.second);
  gHooks.clear();
  std::lock_guard g(gLock);
  gOpen.clear();
}

}  // namespace gvidra
