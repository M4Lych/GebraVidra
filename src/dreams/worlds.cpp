#include "worlds.hpp"
#include "../common.hpp"
#include "../gamedata.hpp"
#include <nlohmann/json.hpp>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <functional>

namespace fs = std::filesystem;
namespace dreams {
namespace {
std::string readFile(const fs::path &p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
struct Tag { int type; size_t value; };

// Little-endian NBT: skip one payload, returns the new offset or npos.
size_t skip(const std::string &d, size_t at, int type, int depth = 0) {
  auto u16 = [&](size_t a) { uint16_t v; memcpy(&v, d.data() + a, 2); return v; };
  auto u32 = [&](size_t a) { uint32_t v; memcpy(&v, d.data() + a, 4); return v; };
  static const size_t fixed[] = {0, 1, 2, 4, 8, 4, 8};
  if (depth > 32 || at >= d.size()) return std::string::npos;
  if (type >= 1 && type <= 6) return at + fixed[type];
  if (type == 8) return at + 2 <= d.size() ? at + 2 + u16(at) : std::string::npos;
  if (type == 7 || type == 11 || type == 12)
    return at + 4 <= d.size() ? at + 4 + size_t(u32(at)) * (type == 7 ? 1 : type == 11 ? 4 : 8) : std::string::npos;
  if (type == 9) {
    if (at + 5 > d.size()) return std::string::npos;
    const int inner = d[at];
    const uint32_t n = u32(at + 1);
    at += 5;
    for (uint32_t i = 0; i < n && inner; ++i)
      if ((at = skip(d, at, inner, depth + 1)) > d.size()) return std::string::npos;
    return at;
  }
  if (type == 10) {
    while (at < d.size()) {
      const int t = d[at++];
      if (!t) return at;
      if (at + 2 > d.size()) break;
      at += 2 + u16(at);
      if ((at = skip(d, at, t, depth + 1)) > d.size()) break;
    }
  }
  return std::string::npos;
}
// Finds a top-level tag of level.dat (8 byte header, then the root compound).
bool find(const std::string &d, const std::string &name, Tag &out) {
  if (d.size() < 12 || d[8] != 10) return false;
  uint16_t len;
  memcpy(&len, d.data() + 9, 2);
  size_t at = 11 + len;
  while (at + 3 <= d.size() && d[at]) {
    const int type = d[at++];
    memcpy(&len, d.data() + at, 2);
    if (at + 2 + len > d.size()) return false;
    const bool hit = d.compare(at + 2, len, name) == 0 && len == name.size();
    at += 2 + len;
    const size_t next = skip(d, at, type);
    if (next > d.size()) return false;
    if (hit) { out = {type, at}; return true; }
    at = next;
  }
  return false;
}
int64_t number(const std::string &d, const char *name) {
  Tag t;
  int64_t v = 0;
  if (find(d, name, t) && t.type >= 1 && t.type <= 4) memcpy(&v, d.data() + t.value, size_t(1) << (t.type - 1));
  return v;
}
void put(std::string &d, const std::string &name, int64_t v) {
  Tag t;
  if (find(d, name, t) && t.type >= 1 && t.type <= 4) memcpy(d.data() + t.value, &v, size_t(1) << (t.type - 1));
}
std::string base64(const std::string &in) {
  static const char *k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  for (size_t i = 0; i < in.size(); i += 3) {
    uint32_t v = 0;
    for (size_t j = 0; j < 3; ++j) v = v << 8 | (i + j < in.size() ? uint8_t(in[i + j]) : 0);
    const size_t left = in.size() - i;
    for (size_t j = 0; j < 4; ++j) out += (j <= left || left >= 3) ? k[v >> (18 - 6 * j) & 63] : '=';
  }
  return out;
}
}  // namespace

std::string menuData(const std::string &configJson) {
  nlohmann::json worlds = nlohmann::json::array();
  std::string servers;
  int icons = 0;
  for (const auto &game : gvidra::gameFolders()) {
    std::error_code ec;
    for (fs::directory_iterator it(game / "minecraftWorlds", ec), end; !ec && it != end; it.increment(ec)) {
      const auto dir = it->path();
      const auto dat = readFile(dir / "level.dat");
      if (dat.empty()) continue;
      std::string name = readFile(dir / "levelname.txt");
      while (!name.empty() && (name.back() == '\n' || name.back() == '\r')) name.pop_back();
      nlohmann::json w = {{"id", dir.filename().string()},
                          {"n", name.empty() ? dir.filename().string() : name},
                          {"m", number(dat, "GameType")},
                          {"t", number(dat, "LastPlayed")}};
      std::error_code e;
      const auto icon = dir / "world_icon.jpeg";
      if (icons < 40 && fs::file_size(icon, e) < 200000 && !e) { w["i"] = base64(readFile(icon)); ++icons; }
      worlds.push_back(std::move(w));
    }
    servers += readFile(game / "minecraftpe" / "external_servers.txt") + "\n";
  }
  return nlohmann::json{{"w", worlds}, {"s", servers}, {"cf", configJson}}
      .dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::string createWorld(const std::string &spec) {
  std::vector<std::string> p;
  for (size_t a = 0;; ) {
    const size_t b = spec.find('|', a);
    p.push_back(spec.substr(a, b - a));
    if (b == std::string::npos) break;
    a = b + 1;
  }
  if (p.size() < 8 || p[0].find('/') != std::string::npos || p[0].find("..") != std::string::npos) return "";
  std::error_code ec;
  for (const auto &game : gvidra::gameFolders()) {
    std::string d = readFile(game / "minecraftWorlds" / p[0] / "level.dat");
    if (d.empty()) continue;
    const int64_t now = time(nullptr);
    const std::string id = "DM" + std::to_string(now);
    put(d, "GameType", atoi(p[2].c_str()));
    put(d, "Difficulty", atoi(p[3].c_str()));
    put(d, "Generator", atoi(p[4].c_str()));
    put(d, "cheatsEnabled", atoi(p[5].c_str()));
    put(d, "commandsEnabled", atoi(p[5].c_str()));
    char *end = nullptr;
    int64_t seed = strtoll(p[6].c_str(), &end, 10);
    if (p[6].empty()) seed = now * 2654435761LL;
    else if (*end) seed = int64_t(std::hash<std::string>{}(p[6]));
    put(d, "RandomSeed", seed);
    put(d, "SpawnY", 32767);
    put(d, "LastPlayed", now);
    put(d, "currentTick", 0);
    for (size_t a = 0; a < p[7].size();) {
      size_t b = p[7].find(',', a);
      if (b == std::string::npos) b = p[7].size();
      const auto rule = p[7].substr(a, b - a);
      const size_t eq = rule.find('=');
      if (eq != std::string::npos) put(d, rule.substr(0, eq), atoi(rule.c_str() + eq + 1));
      a = b + 1;
    }
    Tag t;
    if (find(d, "LevelName", t) && t.type == 8) {
      uint16_t old, len = uint16_t(p[1].size());
      memcpy(&old, d.data() + t.value, 2);
      d.replace(t.value, 2 + old, std::string(reinterpret_cast<char *>(&len), 2) + p[1]);
      const uint32_t total = uint32_t(d.size() - 8);
      memcpy(d.data() + 4, &total, 4);
    }
    const auto dir = game / "minecraftWorlds" / id;
    fs::create_directories(dir, ec);
    std::ofstream out(dir / "level.dat", std::ios::binary);
    out << d;
    std::ofstream(dir / "levelname.txt") << p[1];
    return out.good() ? id : "";
  }
  return "";
}

std::string pingServer(const std::string &host, const std::string &port) {
  addrinfo hints{}, *res = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  if (getaddrinfo(host.c_str(), port.c_str(), &hints, &res) || !res) return "";
  const int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
  std::string out;
  if (fd >= 0) {
    timeval timeout{2, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
    static const uint8_t magic[16] = {0, 255, 255, 0, 254, 254, 254, 254, 253, 253, 253, 253, 18, 52, 86, 120};
    uint8_t query[33] = {1};
    memcpy(query + 9, magic, 16);
    sendto(fd, query, sizeof query, 0, res->ai_addr, res->ai_addrlen);
    char reply[1500];
    const ssize_t n = recv(fd, reply, sizeof reply, 0);
    if (n > 35 && reply[0] == 0x1c) out.assign(reply + 35, size_t(n - 35));
    close(fd);
  }
  freeaddrinfo(res);
  return out;
}
}
