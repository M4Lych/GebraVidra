#include "gacha.hpp"
#include "common.hpp"
#include "marker.hpp"
#include "overlay.hpp"

#include <nlohmann/json.hpp>
#include <stb_image.h>

#include <cstdlib>
#include <fstream>
#include <random>

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

namespace gvidra {
namespace {
struct Item { std::string name, rarity; double weight; fs::path image; };
std::vector<Item> gItems;
std::string gTitle = "GACHA";
fs::path gCollectionFile;
Json gCollection = Json::object();

std::atomic<int64_t> gPulledAt{0};
std::atomic<bool> gRequested{false}, gShowing{false};
std::atomic<int> gW{0}, gH{0};
int gPulled = -1, gDown = 0;  // gDown: what the finger went down on
GLuint gImage = 0;

struct Box { float x, y, w, h; };
Box button() { return {gW * 0.02f, gH * 0.42f, gW * 0.15f, gH * 0.11f}; }
bool inside(const Box &b, float x, float y) { return x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h; }

scene::Colour rarityColour(const std::string &r) {
  if (r == "legendary") return {1.0f, 0.72f, 0.20f};
  if (r == "epic") return {0.72f, 0.40f, 0.95f};
  if (r == "rare") return {0.30f, 0.62f, 1.0f};
  return {0.70f, 0.74f, 0.80f};
}

void roll() {
  double total = 0;
  for (const auto &i : gItems) total += i.weight;
  static std::mt19937 rng{std::random_device{}()};
  double at = std::uniform_real_distribution<double>(0, total)(rng);
  gPulled = int(gItems.size()) - 1;
  for (size_t i = 0; i < gItems.size(); ++i)
    if ((at -= gItems[i].weight) <= 0) { gPulled = int(i); break; }
  const auto &item = gItems[gPulled];
  gCollection[item.name] = gCollection.value(item.name, 0) + 1;
  std::ofstream(gCollectionFile, std::ios::trunc) << gCollection.dump(2);

  if (gImage) glDeleteTextures(1, &gImage);
  gImage = 0;
  int w = 0, h = 0, n = 0;
  if (stbi_info(item.image.c_str(), &w, &h, &n) && w <= 2048 && h <= 2048) {
    if (stbi_uc *px = stbi_load(item.image.c_str(), &w, &h, &n, 4)) {
      GLint tex = 0, align = 4, pbo = 0;
      glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
      glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
      glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
      glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      glGenTextures(1, &gImage);
      glBindTexture(GL_TEXTURE_2D, gImage);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
      glBindTexture(GL_TEXTURE_2D, GLuint(tex));
      glPixelStorei(GL_UNPACK_ALIGNMENT, align);
      glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(pbo));
      stbi_image_free(px);
    }
  }
  gPulledAt = nowMs();
  gShowing = true;
}

}  // namespace

void startGacha(const fs::path &modDir, const fs::path &dlcDir) {
  gItems.clear();
  gCollectionFile = modDir / "config" / "collection.json";
  {
    std::ifstream in(gCollectionFile);
    if (in) gCollection = Json::parse(in, nullptr, false, true);
    if (!gCollection.is_object()) gCollection = Json::object();
  }
  if (dlcDir.empty()) return;
  std::ifstream in(dlcDir / "gacha.json");
  if (!in) return;
  const Json j = Json::parse(in, nullptr, false, true);
  if (!j.is_object() || !j.contains("items") || !j["items"].is_array()) return;
  gTitle = j.value("title", "GACHA");
  for (const auto &e : j["items"]) {
    if (!e.is_object() || !e.contains("name")) continue;
    const std::string image = e.value("image", "");
    gItems.push_back({e.value("name", "?"), e.value("rarity", "common"), std::max(0.001, e.value("weight", 1.0)),
                      image.find("..") == std::string::npos ? dlcDir / image : fs::path()});
  }
  logLine("gacha: %zu items", gItems.size());
}

void resetGacha() {
  gImage = 0;
  gShowing = false;
}

void gachaFrame(int w, int h) {
  if (gItems.empty()) return;
  gW = w;
  gH = h;
  if (!startScreenOpen()) {
    gShowing = false;
    gRequested = false;
    return;
  }
  if (gRequested.exchange(false)) roll();
  static scene::Mesh m;
  m.clear();
  const Box b = button();
  const float unit = std::max(2.f, b.h / 16.f);
  if (!gShowing) {
    scene::rect(m, b.x - 3, b.y - 3, b.w + 6, b.h + 6, {0.86f, 0.72f, 0.38f});
    scene::rect(m, b.x, b.y, b.w, b.h, {0.05f, 0.06f, 0.11f});
    scene::text(m, b.x + (b.w - scene::textWidth(gTitle, unit)) / 2, b.y + (b.h - 7 * unit) / 2, unit, gTitle, {1, 1, 1});
    drawMesh(m, w, h);
    return;
  }
  const Item &item = gItems[gPulled];
  const float grow = std::min(1.f, float(nowMs() - gPulledAt) / 350.f);
  const float cw = h * 0.62f * grow, ch = h * 0.82f * grow, cx = (w - cw) / 2, cy = (h - ch) / 2;
  const auto rc = rarityColour(item.rarity);
  scene::rect(m, 0, 0, w, h, {0, 0, 0, 0.7f});
  scene::rect(m, cx - 6, cy - 6, cw + 12, ch + 12, rc);
  scene::quad(m, cx, cy, cw, ch, {0.08f, 0.09f, 0.16f}, {rc.r * 0.3f, rc.g * 0.3f, rc.b * 0.3f});
  if (grow >= 1.f) {
    const float u = std::max(2.f, h / 220.f);
    auto line = [&](const std::string &s, float y, float scale, scene::Colour c) {
      const float unitNow = std::min(u * scale, cw * 0.92f / std::max(1.f, scene::textWidth(s, 1.f)));
      scene::text(m, cx + (cw - scene::textWidth(s, unitNow)) / 2, y, unitNow, s, c);
    };
    line(item.name, cy + ch * 0.72f, 1.6f, {1, 1, 1});
    line(item.rarity, cy + ch * 0.82f, 1.1f, rc);
    line("OWNED " + std::to_string(gCollection.value(item.name, 0)), cy + ch * 0.90f, 0.8f, {0.7f, 0.74f, 0.85f});
  }
  drawMesh(m, w, h);
  if (gImage && grow >= 1.f) {
    const float side = cw * 0.72f;
    drawImage(gImage, cx + (cw - side) / 2, cy + ch * 0.07f, side, side, w, h);
  }
}

bool gachaTouch(int action, float x, float y) {
  if (gItems.empty() || !startScreenOpen()) return false;
  const bool card = gShowing;
  if (action == 0 || action == 5) gDown = card ? 2 : inside(button(), x, y) ? 1 : 0;
  const bool up = action == 1 || action == 6;
  if (up && card && gDown == 2) gShowing = false;
  if (up && !card && gDown == 1 && inside(button(), x, y)) gRequested = true;
  return card || gDown == 1;
}
}  // namespace gvidra
