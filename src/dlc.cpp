#include "dlc.hpp"
#include "common.hpp"
#include "gamefiles.hpp"

#include <nlohmann/json.hpp>
#include <zlib.h>

#include <algorithm>
#include <cstring>
#include <ctime>
#include <fstream>

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

namespace gvidra {
namespace {
Json readJson(const fs::path &p) {
  std::ifstream in(p);
  return in ? Json::parse(in, nullptr, false, true) : Json();
}
void writeText(const fs::path &p, const std::string &text) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::ofstream(p, std::ios::trunc | std::ios::binary) << text;
}
std::string lower(std::string s) {
  for (auto &c : s) c = char(tolower(static_cast<unsigned char>(c)));
  return s;
}

// Takes packs we enabled earlier out of the global list and puts new ones first.
void setGlobalPacks(const fs::path &game, const Json &remove, const Json &add) {
  const auto file = game / "minecraftpe" / "global_resource_packs.json";
  std::error_code ec;
  Json list = readJson(file);
  if (!list.is_array()) {
    if (fs::exists(file, ec)) return logLine("cannot read %s, left untouched", file.c_str());
    list = Json::array();
  }
  auto contains = [](const Json &set, const Json &entry) {
    for (const auto &e : set)
      if (e.is_object() && entry.is_object() && e.value("pack_id", "a") == entry.value("pack_id", "b")) return true;
    return false;
  };
  Json next = add;
  for (const auto &e : list)
    if (!contains(remove, e) && !contains(add, e)) next.push_back(e);
  if (next != list) writeText(file, next.dump(2));
}

void addServers(const fs::path &game, const fs::path &list) {
  std::ifstream in(list);
  if (!in) return;
  const auto file = game / "minecraftpe" / "external_servers.txt";
  std::string current;
  {
    std::ifstream old(file);
    current.assign(std::istreambuf_iterator<char>(old), {});
  }
  int id = 1 + int(std::count(current.begin(), current.end(), '\n'));
  for (std::string line; std::getline(in, line);) {  // name:address:port
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    const auto first = line.find(':'), last = line.rfind(':');
    if (first == std::string::npos || first == last) continue;
    if (current.find(line.substr(first)) != std::string::npos) continue;  // already listed
    if (!current.empty() && current.back() != '\n') current += '\n';
    current += std::to_string(100 + id++) + ":" + line + ":" + std::to_string(std::time(nullptr)) + "\n";
  }
  writeText(file, current);
}
}  // namespace

std::vector<std::string> listDlc(const fs::path &modDir) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::directory_iterator it(modDir / "dlc", ec), end; !ec && it != end; it.increment(ec))
    if (it->is_directory(ec)) out.push_back(it->path().filename().string());
  std::sort(out.begin(), out.end());
  return out;
}

Palette loadPalette(const fs::path &dir) {
  Palette p{{{{4, 4, 7}, {11, 13, 23}, {33, 38, 58}, {66, 71, 90}, {219, 184, 97}}}};
  if (dir.empty()) return p;
  const Json j = readJson(dir / "theme.json");
  if (!j.is_object() || !j.contains("palette")) return p;
  const auto &list = j["palette"];
  if (!list.is_array() || list.size() != 5) return p;
  for (int i = 0; i < 5; ++i)
    for (int c = 0; c < 3; ++c)
      if (list[i].is_array() && list[i].size() == 3 && list[i][c].is_number())
        p.rgb[i][c] = std::clamp(list[i][c].get<float>(), 0.f, 255.f);
  return p;
}

// Minimal zip reader. Data only: anything that could run as native code is refused.
bool importDlc(const fs::path &zip, const fs::path &modDir, const std::string &id) {
  std::ifstream in(zip, std::ios::binary | std::ios::ate);
  const auto size = in ? in.tellg() : std::streampos(0);
  if (size < 22 || size > 400 * 1024 * 1024) return false;
  std::string data(size_t(size), 0);
  in.seekg(0);
  in.read(data.data(), size);
  auto u16 = [&](size_t a) { uint16_t v; memcpy(&v, &data[a], 2); return v; };
  auto u32 = [&](size_t a) { uint32_t v; memcpy(&v, &data[a], 4); return v; };
  const size_t end = data.rfind("PK\x05\x06");
  if (end == std::string::npos || end + 22 > data.size()) return false;
  size_t at = u32(end + 16);
  const int count = u16(end + 10);
  const fs::path target = modDir / "dlc" / id;
  uint64_t total = 0;
  int written = 0;
  for (int i = 0; i < count && at + 46 <= data.size() && u32(at) == 0x02014b50; ++i) {
    const int method = u16(at + 10), nameLen = u16(at + 28);
    const uint32_t packed = u32(at + 20), full = u32(at + 24), local = u32(at + 42);
    const size_t next = at + 46 + nameLen + u16(at + 30) + u16(at + 32);
    if (at + 46 + nameLen > data.size()) return false;
    const std::string raw = data.substr(at + 46, nameLen);
    at = next;
    if (raw.empty() || raw.back() == '/') continue;
    const fs::path rel = raw;
    bool safe = !rel.is_absolute();
    for (const auto &part : rel) safe &= part != "..";
    const auto ext = lower(rel.extension().string());
    for (const char *bad : {".so", ".dex", ".apk", ".jar", ".sh", ".exe", ".dll", ".levipack"}) safe &= ext != bad;
    if (!safe) continue;
    total += full;
    if (total > 800ull * 1024 * 1024 || size_t(local) + 30 > data.size()) return false;
    const size_t body = local + 30 + u16(local + 26) + u16(local + 28);
    if (body + packed > data.size()) return false;
    std::string out;
    if (method == 0) {
      out = data.substr(body, packed);
    } else if (method == 8 && full <= 300u * 1024 * 1024) {
      out.resize(full);
      z_stream z{};
      if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return false;
      z.next_in = reinterpret_cast<Bytef *>(&data[body]);
      z.avail_in = packed;
      z.next_out = reinterpret_cast<Bytef *>(out.data());
      z.avail_out = full;
      const int r = inflate(&z, Z_FINISH);
      inflateEnd(&z);
      if (full && r != Z_STREAM_END) return false;
    } else {
      continue;
    }
    writeText(target / rel, out);
    ++written;
  }
  logLine("dlc %s: %d files imported", id.c_str(), written);
  return written > 0;
}

void installDlcContent(const fs::path &modDir, const fs::path &dlcDir) {
  const auto record = modDir / "config" / "installed.json";
  Json old = readJson(record);
  const std::string id = dlcDir.empty() ? "" : dlcDir.filename().string();
  std::error_code ec;
  Json done;
  done["dlc"] = id;
  done["folders"] = Json::array();
  done["packs"] = Json::array();
  const Json oldPacks = old.is_object() && old.contains("packs") ? old["packs"] : Json::array();
  // remove packs that belong to a DLC no longer active (worlds are never removed)
  if (old.is_object() && old.contains("folders") && old.value("dlc", "") != id)
    for (const auto &f : old["folders"])
      if (f.is_string() && fs::path(f.get<std::string>()).filename().string().rfind("gvdlc_", 0) == 0)
        fs::remove_all(f.get<std::string>(), ec);

  const auto content = dlcDir / "content";
  for (const auto &game : gameFolders()) {
    Json add = Json::array();
    if (!dlcDir.empty()) {
      for (const char *kind : {"resource_packs", "behavior_packs", "skin_packs", "worlds"}) {
        const bool world = std::string(kind) == "worlds";
        ec.clear();
        for (fs::directory_iterator it(content / kind, ec), end; !ec && it != end; it.increment(ec)) {
          if (!it->is_directory(ec)) continue;
          const auto to = game / (world ? "minecraftWorlds" : kind) / ("gvdlc_" + it->path().filename().string());
          std::error_code copy;
          if (world && fs::exists(to, copy)) continue;  // keep the player's progress
          fs::create_directories(to.parent_path(), copy);
          fs::copy(it->path(), to, fs::copy_options::recursive | fs::copy_options::overwrite_existing, copy);
          if (copy) { logLine("dlc: could not copy %s", to.c_str()); continue; }
          if (!world) done["folders"].push_back(to.string());
          if (std::string(kind) == "resource_packs") {
            const Json m = readJson(to / "manifest.json");
            if (m.is_object() && m.contains("header") && m["header"].contains("uuid")) {
              Json entry;
              entry["pack_id"] = m["header"]["uuid"];
              entry["version"] = m["header"]["version"];
              add.push_back(entry);
              done["packs"].push_back(entry);
            }
          }
        }
      }
      addServers(game, content / "servers.txt");
    }
    setGlobalPacks(game, oldPacks, add);
  }
  writeText(record, done.dump(2));
  if (!id.empty()) logLine("dlc %s content: %zu pack folders", id.c_str(), done["folders"].size());
}

}  // namespace gvidra
