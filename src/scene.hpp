// Geometry for the things GVidra draws itself. Pure math, no GL, so it can be
// previewed on a computer. Coordinates are screen pixels, origin top-left.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace gvidra::scene {

struct Colour { float r, g, b, a = 1; };
struct Vertex { float x, y, r, g, b, a; };
using Mesh = std::vector<Vertex>;

inline void tri(Mesh &m, float ax, float ay, float bx, float by, float cx, float cy, Colour c) {
  m.push_back({ax, ay, c.r, c.g, c.b, c.a});
  m.push_back({bx, by, c.r, c.g, c.b, c.a});
  m.push_back({cx, cy, c.r, c.g, c.b, c.a});
}
inline void quad(Mesh &m, float x, float y, float w, float h, Colour top, Colour bottom) {
  m.push_back({x, y, top.r, top.g, top.b, top.a});
  m.push_back({x + w, y, top.r, top.g, top.b, top.a});
  m.push_back({x + w, y + h, bottom.r, bottom.g, bottom.b, bottom.a});
  m.push_back({x, y, top.r, top.g, top.b, top.a});
  m.push_back({x + w, y + h, bottom.r, bottom.g, bottom.b, bottom.a});
  m.push_back({x, y + h, bottom.r, bottom.g, bottom.b, bottom.a});
}
inline void rect(Mesh &m, float x, float y, float w, float h, Colour c) { quad(m, x, y, w, h, c, c); }

// A small block seen from above and to the side: three shaded faces.
inline void cube(Mesh &m, float x, float y, float s, Colour c) {
  const float h = s * 0.5f, q = s * 0.29f;
  auto shade = [c](float k) { return Colour{std::min(1.f, c.r * k), std::min(1.f, c.g * k), std::min(1.f, c.b * k), c.a}; };
  const Colour top = shade(1.25f), left = shade(0.85f), right = shade(0.6f);
  tri(m, x, y - h, x + h, y - q, x, y, top);
  tri(m, x, y - h, x, y, x - h, y - q, top);
  tri(m, x - h, y - q, x, y, x, y + h, left);
  tri(m, x - h, y - q, x, y + h, x - h, y + q, left);
  tri(m, x, y, x + h, y - q, x + h, y + q, right);
  tri(m, x, y, x + h, y + q, x, y + h, right);
}

// 5x7 font, one byte per column, low bit on top: 0-9 then A-Z
inline constexpr uint8_t kFont[36][5] = {
    {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},
    {60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
    {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},
    {62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},
    {70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
    {7,8,112,8,7},{97,81,73,69,67}};
inline const uint8_t *glyph(char ch) {
  const int c = std::toupper(static_cast<unsigned char>(ch));
  if (c >= '0' && c <= '9') return kFont[c - '0'];
  if (c >= 'A' && c <= 'Z') return kFont[c - 'A' + 10];
  return nullptr;
}
inline float textWidth(const std::string &s, float unit) { return s.empty() ? 0 : (s.size() * 6 - 1) * unit; }
inline void text(Mesh &m, float x, float y, float unit, const std::string &s, Colour c) {
  for (size_t i = 0; i < s.size(); ++i)
    if (const uint8_t *g = glyph(s[i]))
      for (int col = 0; col < 5; ++col)
        for (int row = 0; row < 7; ++row)
          if (g[col] >> row & 1) rect(m, x + (i * 6 + col) * unit, y + row * unit, unit, unit, c);
}

// ---- the opening animation -----------------------------------------------
// Act 1: letter tiles tumble into the studio mark on a plain colour.
// Act 2: a square window opens onto a lava cave and the title falls in.
// t: seconds since start, leave: 0..1 fade-out, progress: loading bar.
inline float noise(int i, float k) {
  const float v = std::sin(i * 12.9898f + k * 78.233f) * 43758.5453f;
  return v - std::floor(v);
}
inline float easeOut(float v) {
  v = std::clamp(v, 0.f, 1.f);
  const float u = 1 - v;
  return 1 - u * u * u;
}
inline void turned(Mesh &m, float cx, float cy, float dx, float dy, float w, float h, float angle, Colour c) {
  const float co = std::cos(angle), si = std::sin(angle);
  auto at = [&](float x, float y, float &ox, float &oy) { ox = cx + x * co - y * si; oy = cy + x * si + y * co; };
  float ax, ay, bx, by, ex, ey, fx, fy;
  at(dx, dy, ax, ay);
  at(dx + w, dy, bx, by);
  at(dx + w, dy + h, ex, ey);
  at(dx, dy + h, fx, fy);
  tri(m, ax, ay, bx, by, ex, ey, c);
  tri(m, ax, ay, ex, ey, fx, fy, c);
}

inline void cave(Mesh &m, float W, float H, float t) {
  const float zoom = 1.18f - 0.18f * easeOut(t / 4.f);
  auto X = [&](float x) { return W / 2 + (x - W / 2) * zoom; };
  auto Y = [&](float y) { return H / 2 + (y - H / 2) * zoom; };
  auto block = [&](float x, float y, float w, float h, Colour c) { rect(m, X(x), Y(y), w * zoom, h * zoom, c); };
  quad(m, 0, 0, W, H, {0.05f, 0.05f, 0.10f}, {0.16f, 0.07f, 0.04f});
  quad(m, X(W * 0.55f), Y(0), W * 0.2f * zoom, H * 0.6f * zoom, {0.35f, 0.45f, 0.62f, 0.55f}, {0.2f, 0.2f, 0.3f, 0});

  const float cell = H / 14.f;
  static const Colour kRock[3] = {{0.17f, 0.10f, 0.10f}, {0.11f, 0.065f, 0.07f}, {0.055f, 0.035f, 0.045f}};
  for (int layer = 0; layer < 3; ++layer) {
    const float drift = std::sin(t * 0.18f) * cell * (layer + 1) * 0.35f;
    const float size = cell * (0.75f + layer * 0.25f);
    for (int i = -2; i * size < W + 2 * size; ++i) {
      const float edge = std::fabs((i * size) / W - 0.5f) * 2;  // walls rise toward the sides
      const int floor = 1 + int(noise(i, layer + 1.f) * 2 + edge * edge * (4.5f - layer));
      const int roof = int(noise(i, layer + 9.f) * 2 + edge * edge * (3.5f - layer * 0.6f));
      for (int k = 0; k < floor; ++k) {
        Colour c = kRock[layer];
        const float v = 0.85f + noise(i * 31 + k, layer + 3.f) * 0.3f;
        c = {c.r * v, c.g * v, c.b * v};
        block(i * size + drift, H - (k + 1) * size, size + 1, size + 1, c);
        if (k == floor - 1) block(i * size + drift, H - (k + 1) * size, size + 1, size * 0.14f, {c.r * 2.1f, c.g * 1.6f, c.b * 1.3f});
      }
      for (int k = 0; k < roof; ++k) block(i * size + drift, k * size, size + 1, size + 1, kRock[layer]);
    }
    if (layer == 1) {  // lava falls between the middle and near walls
      for (int f = 0; f < 3; ++f) {
        const float x = W * (f == 0 ? 0.36f : f == 1 ? 0.68f : 0.83f), top = H * (0.52f + 0.08f * f);
        const float flick = 0.85f + 0.15f * std::sin(t * 7 + f * 2);
        block(x - cell * 0.9f, top, cell * 2.3f, H - top, {1, 0.35f, 0.05f, 0.14f * flick});
        block(x, top, cell * 0.5f, H - top, {1.0f * flick, 0.45f * flick, 0.05f});
        for (int k = 0; k < 6; ++k) {
          const float y = top + std::fmod(t * cell * 2.4f + k * cell * 1.3f, H - top);
          block(x + cell * 0.1f, y, cell * 0.22f, cell * 0.4f, {1, 0.85f, 0.3f, 0.9f});
        }
        block(x - cell * 1.6f, H - cell * 1.1f, cell * 3.7f, cell * 0.35f, {1, 0.5f, 0.08f, flick});
      }
    }
  }
  for (int i = 0; i < 6; ++i) {  // torches
    const float x = W * (0.07f + 0.17f * i), y = H * (0.45f + 0.18f * noise(i, 4));
    const float f = 0.8f + 0.2f * std::sin(t * 9 + i * 1.7f);
    block(x - cell * 0.55f, y - cell * 0.55f, cell * 1.3f, cell * 1.3f, {1, 0.65f, 0.2f, 0.10f * f});
    block(x, y, cell * 0.2f, cell * 0.2f, {1, 0.85f * f, 0.45f});
    block(x + cell * 0.04f, y + cell * 0.2f, cell * 0.12f, cell * 0.45f, {0.35f, 0.22f, 0.12f});
  }
  for (int i = 0; i < 45; ++i) {  // embers
    const float life = std::fmod(noise(i, 5) + t * (0.08f + 0.1f * noise(i, 6)), 1.f);
    const float x = W * noise(i, 7) + std::sin(t + i) * cell * 0.4f, y = H * (1.05f - life);
    const float d = cell * 0.09f;
    block(x, y, d, d, {1, 0.6f, 0.15f, (1 - life) * 0.9f});
  }
}

inline void studio(Mesh &m, float W, float H, float t) {
  quad(m, 0, 0, W, H, {0.04f, 0.36f, 0.50f}, {0.03f, 0.29f, 0.43f});
  const std::string name = "GebraVidra";
  const float unit = std::min(W / 60.f, H / 26.f);
  const float left = (W - textWidth(name, unit)) / 2, cy = H * 0.47f;
  for (int i = 0; i < 6; ++i) {
    const float k = easeOut((t - 0.15f - i * 0.17f) / 1.1f);
    if (k <= 0) continue;
    const float cx = left + (i * 6 + 2.5f) * unit;
    const float angle = (1 - k) * (1 + int(noise(i, 2) * 3)) * 1.5708f * (i % 2 ? -1 : 1);
    const bool locked = k > 0.93f;
    const char shown = locked ? name[i] : "XHZEKNTVAWMY"[(int(t * 11) + i * 5) % 12];
    const float grow = 1 + (1 - k) * 0.5f;
    if (!locked) turned(m, cx, cy, -2.5f * unit * grow, -3.5f * unit * grow, 5 * unit * grow, 7 * unit * grow, angle, {1, 1, 1, 0.22f});
    if (const uint8_t *g = glyph(shown))
      for (int col = 0; col < 5; ++col)
        for (int row = 0; row < 7; ++row)
          if (g[col] >> row & 1)
            turned(m, cx, cy, (col - 2.5f) * unit * grow, (row - 3.5f) * unit * grow, unit * grow + 0.5f, unit * grow + 0.5f, angle, {1, 1, 1, std::min(1.f, k * 2)});
  }
  const std::string by = "By M4Lych";
  const float small = unit * 0.3f;
  text(m, (W - textWidth(by, small)) / 2, cy + unit * 5.2f, small, by, {1, 1, 1, easeOut((t - 1.7f) / 0.5f)});
}

inline void title(Mesh &m, float W, float H, float t) {
  const std::string name = "GebraVidra";
  const float unit = std::min(W / 62.f, H / 24.f);
  const float left = (W - textWidth(name, unit)) / 2, top = H * 0.13f;
  int n = 0;
  for (size_t letter = 0; letter < name.size(); ++letter)
    for (int col = 0; col < 5; ++col)
      for (int row = 0; row < 7; ++row) {
        if (!(glyph(name[letter])[col] >> row & 1)) continue;
        ++n;
        const float k = std::clamp((t - letter * 0.14f - (6 - row) * 0.035f - noise(n, 9) * 0.12f) / 0.45f, 0.f, 1.f);
        if (k <= 0) continue;
        const float x = left + (letter * 6 + col) * unit;
        const float fall = (1 - k * k) * H * (0.25f + noise(n, 8) * 0.2f);
        const float y = top + row * unit - fall;
        const float shade = 1.f - row * 0.045f;
        rect(m, x + unit * 0.22f, y + unit * 0.32f, unit, unit, {0, 0, 0, 0.65f});  // depth
        rect(m, x, y, unit + 0.5f, unit + 0.5f, {0.88f * shade, 0.90f * shade, 0.93f * shade});
        rect(m, x, y, unit, unit * 0.16f, {1, 1, 1, 0.8f});
      }
}

// the glowing frame of the square window
inline void rim(Mesh &m, float W, float H, float hw, float hh, float open) {
  const float r = std::max(4.f, H * 0.012f);
  for (int side = 0; side < 4; ++side)
    rect(m, W / 2 - hw - (side == 2 ? r : 0), H / 2 - hh - (side == 0 ? r : 0) + (side == 1 ? 2 * hh : 0),
         side < 2 ? 2 * hw : r, side < 2 ? r : 2 * hh, {1, 0.76f, 0.3f, 1 - open});
}

// what sits on top of the cave: title, credit, loading bar, fade-out
inline void front(Mesh &m, float W, float H, float since, float open, float leave, float progress) {
  if (since > 0.9f) title(m, W, H, since - 0.9f);
  if (open >= 1) {
    const float show = easeOut((since - 1.6f) / 0.5f);
    const std::string foot = "Discord.gg/YJscqJknMZ";
    const float small = H / 300.f;
    text(m, (W - textWidth(foot, small)) / 2, H * 0.885f, small, foot, {0.85f, 0.87f, 0.95f, show * 0.85f});
    const std::string by = "BY M4LYCH";
    text(m, (W - textWidth(by, small)) / 2, H * 0.845f, small, by, {0.85f, 0.87f, 0.95f, show * 0.85f});
    const float bw = W * 0.28f, bh = std::max(5.f, H * 0.009f), bx = (W - bw) / 2, by2 = H * 0.93f;
    rect(m, bx - 2, by2 - 2, bw + 4, bh + 4, {0.86f, 0.72f, 0.38f, show});
    rect(m, bx, by2, bw, bh, {0.02f, 0.02f, 0.05f, show});
    rect(m, bx, by2, bw * std::clamp(progress, 0.f, 1.f), bh, {1, 0.62f, 0.15f, show});
  }
  if (leave > 0) rect(m, 0, 0, W, H, {0, 0, 0, leave});
}

// the original animation, used when the video cannot be decoded
inline void intro(Mesh &m, float W, float H, float t, float leave, float progress) {
  constexpr float kOpen = 3.0f, kWindow = 0.75f;
  const float open = (t - kOpen) / kWindow;
  if (open < 1) studio(m, W, H, t);
  if (open > 0) {
    if (open >= 1) {
      cave(m, W, H, t - kOpen);
    } else {  // the window: draw the cave, then repaint the studio colour around it
      cave(m, W, H, t - kOpen);
      const float e = open * open, hw = W * 0.55f * e, hh = H * 0.55f * e;
      const Colour c{0.035f, 0.32f, 0.46f};
      rect(m, 0, 0, W, H / 2 - hh, c);
      rect(m, 0, H / 2 + hh, W, H / 2 - hh, c);
      rect(m, 0, H / 2 - hh, W / 2 - hw, hh * 2, c);
      rect(m, W / 2 + hw, H / 2 - hh, W / 2 - hw, hh * 2, c);
      rim(m, W, H, hw, hh, open);
    }
  }
  front(m, W, H, t - kOpen, open, leave, progress);
}


// ---- the world picker: space around one big planet -------------------------
struct V3 { float x, y, z; };
inline float lattice(int x, int y, int z) {
  unsigned h = unsigned(x) * 374761393u + unsigned(y) * 668265263u + unsigned(z) * 2147483647u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return float(h & 0xFFFF) / 65535.f;
}
inline float smoothNoise(V3 p) {
  const int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z));
  auto f = [](float v) { v -= std::floor(v); return v * v * (3 - 2 * v); };
  auto mix = [](float a, float b, float t) { return a + (b - a) * t; };
  const float u = f(p.x), v = f(p.y), w = f(p.z);
  return mix(mix(mix(lattice(x, y, z), lattice(x + 1, y, z), u), mix(lattice(x, y + 1, z), lattice(x + 1, y + 1, z), u), v),
             mix(mix(lattice(x, y, z + 1), lattice(x + 1, y, z + 1), u), mix(lattice(x, y + 1, z + 1), lattice(x + 1, y + 1, z + 1), u), v), w);
}
inline constexpr int kPlanets = 4;
inline const char *planetName(int kind) {
  static const char *const names[kPlanets] = {"TERRA", "ARES", "GLACIA", "AMBER"};
  return names[((kind % kPlanets) + kPlanets) % kPlanets];
}
inline Colour ground(int kind, V3 d, float t) {
  const V3 p{d.x * 2.3f + 11, d.y * 2.3f + 5, d.z * 2.3f + 3};
  const float n = smoothNoise(p) * 0.65f + smoothNoise({p.x * 2.6f, p.y * 2.6f, p.z * 2.6f}) * 0.35f;
  Colour c;
  switch (kind) {
    case 1: c = n > 0.56f ? Colour{0.80f, 0.42f, 0.24f} : n > 0.42f ? Colour{0.66f, 0.28f, 0.17f} : Colour{0.44f, 0.18f, 0.13f}; break;
    case 2: c = n > 0.55f ? Colour{0.95f, 0.98f, 1.0f} : n > 0.40f ? Colour{0.66f, 0.85f, 0.97f} : Colour{0.34f, 0.60f, 0.85f}; break;
    case 3: {
      const float band = std::sin(d.y * 13 + n * 4);
      c = band > 0.35f ? Colour{0.95f, 0.78f, 0.45f} : band > -0.35f ? Colour{0.82f, 0.54f, 0.28f} : Colour{0.62f, 0.34f, 0.22f};
      break;
    }
    default: c = n > 0.60f ? Colour{0.42f, 0.62f, 0.25f} : n > 0.52f ? Colour{0.30f, 0.66f, 0.30f}
                 : n > 0.49f ? Colour{0.83f, 0.76f, 0.50f} : n > 0.36f ? Colour{0.16f, 0.42f, 0.80f} : Colour{0.10f, 0.27f, 0.62f};
  }
  if (kind == 0 || kind == 2) {  // drifting clouds
    const float cloud = smoothNoise({d.x * 4 + t * 0.12f, d.y * 6, d.z * 4});
    if (cloud > 0.68f) c = {0.93f, 0.95f, 0.98f};
  }
  return c;
}
inline V3 spin(V3 p, float yaw, float pitch) {
  const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
  const V3 a{p.x * cy + p.z * sy, p.y, -p.x * sy + p.z * cy};
  return {a.x, a.y * cp - a.z * sp, a.y * sp + a.z * cp};
}
inline V3 unitOf(V3 p) {
  const float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
  return {p.x / l, p.y / l, p.z / l};
}

// one surface patch, given by its four corners on the unit planet
inline void patch(Mesh &m, const V3 (&c)[4], V3 normal, float cx, float cy, float r, float yaw, float pitch, int kind, float t) {
  const V3 n = spin(normal, yaw, pitch);
  if (n.z <= 0) return;  // faces away
  const float light = std::clamp(n.x * -0.55f + n.y * 0.45f + n.z * 0.70f, 0.f, 1.f) * 0.85f + 0.2f;
  Colour col = ground(kind, unitOf(normal), t);
  col = {std::min(1.f, col.r * light), std::min(1.f, col.g * light), std::min(1.f, col.b * light)};
  float px[4], py[4];
  for (int i = 0; i < 4; ++i) {
    const V3 v = spin(c[i], yaw, pitch);
    const float depth = 1 + v.z * 0.12f;
    px[i] = cx + v.x * r * depth;
    py[i] = cy - v.y * r * depth;
  }
  tri(m, px[0], py[0], px[1], py[1], px[2], py[2], col);
  tri(m, px[0], py[0], px[2], py[2], px[3], py[3], col);
}

inline void planet(Mesh &m, float cx, float cy, float r, float t, bool cubic, int kind) {
  const float yaw = t * 0.22f, pitch = 0.38f;
  if (cubic) {
    constexpr int N = 12;
    const float k = 0.74f;  // cube half size
    static const V3 face[6][3] = {{{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
                                  {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
                                  {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
    for (const auto &f : face)
      for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j) {
          auto at = [&](int a, int b) {
            const float u = (2.f * a / N - 1), v = (2.f * b / N - 1);
            return V3{(f[0].x + f[1].x * u + f[2].x * v) * k, (f[0].y + f[1].y * u + f[2].y * v) * k, (f[0].z + f[1].z * u + f[2].z * v) * k};
          };
          const V3 corners[4] = {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)};
          const V3 mid = at(i, j), far = at(i + 1, j + 1);
          // colour from the patch centre, shade from the face
          const V3 centre{(mid.x + far.x) / 2, (mid.y + far.y) / 2, (mid.z + far.z) / 2};
          const V3 n = spin(f[0], yaw, pitch);
          if (n.z <= 0) continue;
          const float light = std::clamp(n.x * -0.55f + n.y * 0.45f + n.z * 0.70f, 0.f, 1.f) * 0.85f + 0.22f;
          Colour col = ground(kind, unitOf(centre), t);
          col = {std::min(1.f, col.r * light), std::min(1.f, col.g * light), std::min(1.f, col.b * light)};
          float px[4], py[4];
          for (int q = 0; q < 4; ++q) {
            const V3 v = spin(corners[q], yaw, pitch);
            const float depth = 1 + v.z * 0.12f;
            px[q] = cx + v.x * r * depth;
            py[q] = cy - v.y * r * depth;
          }
          tri(m, px[0], py[0], px[1], py[1], px[2], py[2], col);
          tri(m, px[0], py[0], px[2], py[2], px[3], py[3], col);
        }
    return;
  }
  constexpr int kLat = 28, kLon = 48;
  auto at = [](int i, int j) {
    const float la = -1.5708f + 3.14159f * i / kLat, lo = 6.28318f * j / kLon;
    return V3{std::cos(la) * std::sin(lo), std::sin(la), std::cos(la) * std::cos(lo)};
  };
  for (int i = 0; i < kLat; ++i)
    for (int j = 0; j < kLon; ++j) {
      const V3 c[4] = {at(i, j), at(i, j + 1), at(i + 1, j + 1), at(i + 1, j)};
      const V3 n = unitOf({c[0].x + c[2].x, c[0].y + c[2].y, c[0].z + c[2].z});
      patch(m, c, n, cx, cy, r, yaw, pitch, kind, t);
    }
}

inline void disc(Mesh &m, float cx, float cy, float r, Colour inner, Colour outer, float inside = 0) {
  constexpr int N = 40;
  for (int i = 0; i < N; ++i) {
    const float a = 6.28318f * i / N, b = 6.28318f * (i + 1) / N;
    auto v = [&](float ang, float rad, Colour c) { m.push_back({cx + std::cos(ang) * rad, cy + std::sin(ang) * rad, c.r, c.g, c.b, c.a}); };
    v(a, inside, inner); v(a, r, outer); v(b, r, outer);
    v(a, inside, inner); v(b, r, outer); v(b, inside, inner);
  }
}

inline void space(Mesh &m, float W, float H, float t, bool cubic, int kind) {
  quad(m, 0, 0, W, H, {0.008f, 0.012f, 0.035f}, {0.03f, 0.055f, 0.13f});
  disc(m, W * 0.62f, H * 0.2f, H * 0.6f, {0.25f, 0.12f, 0.45f, 0.20f}, {0.25f, 0.12f, 0.45f, 0});
  disc(m, W * 0.95f, H * 0.85f, H * 0.7f, {0.05f, 0.30f, 0.45f, 0.20f}, {0.05f, 0.30f, 0.45f, 0});
  for (int i = 0; i < 260; ++i) {
    const float x = std::fmod(noise(i, 11) * W + t * (2 + noise(i, 12) * 7), W), y = noise(i, 13) * H;
    const float s = 1 + noise(i, 14) * H * 0.0035f;
    const float a = 0.35f + 0.65f * std::fabs(std::sin(t * (0.4f + noise(i, 15)) + i));
    rect(m, x, y, s, s, {0.8f, 0.87f, 1, a});
  }
  const float cx = W * 0.785f, cy = H * 0.50f, r = H * 0.255f;
  auto moon = [&](bool front) {
    for (int i = 0; i < 3; ++i) {
      const float a = t * (0.25f + 0.09f * i) + i * 2.1f;
      if ((std::sin(a) > 0) != front) continue;
      const float x = cx + std::cos(a) * r * (1.45f + 0.22f * i), y = cy + std::sin(a) * r * 0.45f + std::cos(a) * r * 0.2f;
      cube(m, x, y, r * (0.13f - 0.02f * i) * (1 + std::sin(a) * 0.25f), {0.55f, 0.58f, 0.66f});
    }
  };
  for (int i = 0; i < 90; ++i) {  // orbit path
    const float a = 6.28318f * i / 90;
    rect(m, cx + std::cos(a) * r * 1.67f, cy + std::sin(a) * r * 0.45f + std::cos(a) * r * 0.2f, 2, 2, {0.6f, 0.75f, 1, 0.35f});
  }
  moon(false);
  disc(m, cx, cy, r * 1.32f, {0.35f, 0.65f, 1, 0.30f}, {0.35f, 0.65f, 1, 0}, r * (cubic ? 0.7f : 0.98f));
  planet(m, cx, cy, r, t, cubic, kind);
  moon(true);

  {  // a little rocket crossing every few seconds
    const float k = std::fmod(t, 11.f) / 6.f;
    if (k < 1) {
      const float x = W * (0.45f + 0.62f * k), y = H * (0.34f - 0.30f * k), ang = std::atan2(-0.30f * H, 0.62f * W);
      const float u = H * 0.012f;
      turned(m, x, y, -u * 5.5f, -u * 0.6f, u * 3, u * 1.2f, ang, {1, 0.62f, 0.15f, 0.9f});
      turned(m, x, y, -u * 9, -u * 0.3f, u * 3.6f, u * 0.6f, ang, {1, 0.4f, 0.1f, 0.45f});
      turned(m, x, y, -u * 2.5f, -u, u * 5, u * 2, ang, {0.92f, 0.94f, 0.97f});
      turned(m, x, y, u * 2.5f, -u * 0.6f, u * 1.2f, u * 1.2f, ang, {0.75f, 0.2f, 0.18f});
      turned(m, x, y, -u * 2.5f, -u * 2, u * 1.4f, u, ang, {0.75f, 0.2f, 0.18f});
      turned(m, x, y, -u * 2.5f, u, u * 1.4f, u, ang, {0.75f, 0.2f, 0.18f});
    }
  }
  const float u = std::max(2.f, H / 270.f);
  const std::string name = std::string("PLANET ") + planetName(kind);
  text(m, cx - textWidth(name, u * 1.3f) / 2, cy + r * 1.42f, u * 1.3f, name, {0.93f, 0.95f, 1});
  const std::string sub = "TAP A WORLD TO SCAN";
  text(m, cx - textWidth(sub, u * 0.7f) / 2, cy + r * 1.42f + u * 14, u * 0.7f, sub, {0.55f, 0.68f, 0.9f, 0.9f});
}

// leaving the world picker: stars stretch into a jump
inline void warp(Mesh &m, float W, float H, float k) {
  const float fade = 1 - k;
  rect(m, 0, 0, W, H, {0.02f, 0.04f, 0.12f, fade * fade * 0.8f});
  for (int i = 0; i < 160; ++i) {
    const float ang = noise(i, 21) * 6.2832f, d = (0.05f + noise(i, 22) * 0.5f + k * 1.2f) * W * 0.6f;
    const float len = (0.02f + k * 0.25f) * W * noise(i, 23);
    turned(m, W / 2, H / 2, d, -1.2f, len, 2.4f, ang, {0.8f, 0.88f, 1, fade});
  }
}

}  // namespace gvidra::scene
