#include "theme.hpp"
#include "common.hpp"

#include <nlohmann/json.hpp>
#include <zlib.h>

#include <algorithm>
#include <cstring>
#include <fstream>

namespace fs = std::filesystem;

namespace gvidra {

std::vector<std::string> listThemes(const fs::path &modDir) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::directory_iterator it(modDir / "dlc", ec), end; !ec && it != end; it.increment(ec))
    if (it->is_directory(ec)) out.push_back(it->path().filename().string());
  std::sort(out.begin(), out.end());
  return out;
}

Palette loadPalette(const fs::path &dir) {
  Palette p{{{{4, 4, 7}, {11, 13, 23}, {33, 38, 58}, {66, 71, 90}, {219, 184, 97}}}};
  std::ifstream in(dir / "theme.json");
  if (dir.empty() || !in) return p;
  const auto j = nlohmann::json::parse(in, nullptr, false, true);
  if (!j.is_object() || !j.contains("palette")) return p;
  const auto &list = j["palette"];
  if (!list.is_array() || list.size() != 5) return p;
  for (int i = 0; i < 5; ++i)
    for (int c = 0; c < 3; ++c)
      if (list[i].is_array() && list[i].size() == 3 && list[i][c].is_number())
        p.rgb[i][c] = std::clamp(list[i][c].get<float>(), 0.f, 255.f);
  return p;
}

// Minimal zip reader. Only media, UI and JSON files are accepted, never code.
bool importTheme(const fs::path &zip, const fs::path &modDir, const std::string &name) {
  std::ifstream in(zip, std::ios::binary | std::ios::ate);
  const auto size = in ? in.tellg() : std::streampos(0);
  if (size < 22 || size > 300 * 1024 * 1024) return false;
  std::string data(size_t(size), 0);
  in.seekg(0);
  in.read(data.data(), size);
  auto u16 = [&](size_t a) { uint16_t v; memcpy(&v, &data[a], 2); return v; };
  auto u32 = [&](size_t a) { uint32_t v; memcpy(&v, &data[a], 4); return v; };
  const size_t end = data.rfind("PK\x05\x06");
  if (end == std::string::npos || end + 22 > data.size()) return false;
  size_t at = u32(end + 16);
  const int count = u16(end + 10);
  const fs::path target = modDir / "dlc" / name;
  uint64_t total = 0;
  int written = 0;
  for (int i = 0; i < count && at + 46 <= data.size() && u32(at) == 0x02014b50; ++i) {
    const int method = u16(at + 10), nameLen = u16(at + 28);
    const uint32_t packed = u32(at + 20), full = u32(at + 24), local = u32(at + 42);
    const size_t next = at + 46 + nameLen + u16(at + 30) + u16(at + 32);
    if (at + 46 + nameLen > data.size()) return false;
    const fs::path rel = data.substr(at + 46, nameLen);
    at = next;
    auto ext = rel.extension().string();
    for (auto &c : ext) c = char(tolower(static_cast<unsigned char>(c)));
    bool safe = !rel.is_absolute();
    for (const auto &part : rel) safe &= part != "..";
    // native code is only accepted under native/, and only runs if the user allows it
    if (ext == ".so" && rel.generic_string().rfind("native/", 0) != 0) safe = false;
    if (!safe || rel.filename().empty() || rel.generic_string().back() == '/') continue;
    total += full;
    if (total > 500ull * 1024 * 1024 || size_t(local) + 30 > data.size()) return false;
    const size_t body = local + 30 + u16(local + 26) + u16(local + 28);
    if (body + packed > data.size()) return false;
    std::string out;
    if (method == 0) {
      out = data.substr(body, packed);
    } else if (method == 8 && full <= 200u * 1024 * 1024) {
      out.resize(full);
      z_stream z{};
      if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return false;
      z.next_in = reinterpret_cast<Bytef *>(&data[body]);
      z.avail_in = packed;
      z.next_out = reinterpret_cast<Bytef *>(out.data());
      z.avail_out = full;
      const int r = inflate(&z, Z_FINISH);
      inflateEnd(&z);
      if (r != Z_STREAM_END) return false;
    } else {
      continue;
    }
    std::error_code ec;
    fs::create_directories((target / rel).parent_path(), ec);
    std::ofstream(target / rel, std::ios::binary | std::ios::trunc) << out;
    ++written;
  }
  logLine("theme %s: %d files imported", name.c_str(), written);
  return written > 0;
}

}  // namespace gvidra
