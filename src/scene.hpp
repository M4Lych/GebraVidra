// Platform-independent scene, UI state and parsing for GVidra. Author: M4Lych
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>
#include "stb_truetype.h"

namespace gv {

struct World { std::string id, name; long long mtime = 0; };
struct Server { std::string name, host; int port = 19132; };
struct Friend { std::string name; };
struct Realm { std::string code; };
struct Data { std::vector<World> worlds; std::vector<Server> servers; std::vector<Friend> friends; std::vector<Realm> realms; };
struct Vtx { float x, y, u, v, r, g, b, a; };
struct Color { float r, g, b, a = 1; };

struct Font { stbtt_bakedchar glyph[96]; };  // 512x512 atlas; last texel is solid white

inline bool bakeFont(const unsigned char* ttf, std::vector<unsigned char>& atlas, Font& f) {
    atlas.assign(512 * 512, 0);
    if (stbtt_BakeFontBitmap(ttf, 0, 40.f, atlas.data(), 512, 512, 32, 96, f.glyph) <= 0) return false;
    atlas.back() = 255;
    return true;
}

// external_servers.txt line: index:name:host:port:timestamp
inline std::vector<Server> parseServers(const std::string& text) {
    std::vector<Server> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ':')) line.pop_back();
        std::vector<std::string> p;
        std::istringstream ls(line);
        for (std::string part; std::getline(ls, part, ':');) p.push_back(part);
        const size_t n = p.size();
        if (n < 5) continue;
        const int port = std::atoi(p[n - 2].c_str());
        if (port <= 0 || port > 65535) continue;
        std::string name = p[1];
        for (size_t i = 2; i < n - 3; ++i) name += ":" + p[i];
        out.push_back({name, p[n - 3], port});
    }
    return out;
}

enum class Act { None, Toggle, Mode, Tab, Create, World, Friend, Join, Realm, Realms, AddServer, RealmCode,
                 More, ZoomIn, ZoomOut, Recenter, Key, Del, Ok, Cancel, Field };
struct Hit { float x, y, w, h; Act act; int index; float wx = 0, wy = 0; };
enum class Modal { None, AddServer, RealmCode };
// What the platform layer must do.
struct Cmd { enum Kind { None, Uri, CreateWorld, OpenPlay, SaveMode, Rescan } kind = None;
             std::string host, query, saveRealm; };
struct Cam { float x = 0, y = 0, z = 1; };
struct Ui {
    bool open = false, cube = false;
    int tab = 0, page = 0, field = 0;
    Modal modal = Modal::None;
    std::string input[2];
    Cam cam, goal;
    float enter = 0, tabLine = 0, dive = -1;  // seconds since tab change, underline position, launch timer
    Hit diveHit{};
};

inline void showTab(Ui& ui, int tab) {
    ui.tab = tab; ui.page = 0; ui.enter = 0; ui.dive = -1; ui.modal = Modal::None;
    ui.goal = {0, 0, tab == 0 ? 1.2f : 1.f}; ui.cam = {0, 0, 0.45f};  // cinematic fly-in
}

// Turns a finished tap (or launch) into a UI change and, when needed, a platform command.
inline Cmd apply(Ui& ui, const Data& d, const Hit& h) {
    Cmd c;
    auto uri = [&](std::string host, std::string query) {
        c.kind = Cmd::Uri; c.host = std::move(host); c.query = std::move(query);
        ui.open = false; ui.modal = Modal::None;
    };
    auto closeWith = [&](Cmd::Kind k) { c.kind = k; ui.open = false; };
    auto has = [&](const auto& v) { return h.index >= 0 && h.index < static_cast<int>(v.size()); };
    auto zoom = [&](float f) { ui.goal.z = std::clamp(ui.goal.z * f, 0.35f, 5.f); };
    switch (h.act) {
    case Act::Toggle: ui.open = !ui.open; if (ui.open) { showTab(ui, ui.tab); c.kind = Cmd::Rescan; } break;
    case Act::Mode: ui.cube = !ui.cube; c.kind = Cmd::SaveMode; break;
    case Act::Tab: showTab(ui, h.index); break;
    case Act::Create: closeWith(Cmd::CreateWorld); break;
    case Act::World: if (has(d.worlds)) uri("", "load=" + d.worlds[h.index].id); break;
    case Act::Friend: case Act::Realms: closeWith(Cmd::OpenPlay); break;
    case Act::Join:
        if (has(d.servers))
            uri("connect", "serverUrl=" + d.servers[h.index].host + "&serverPort=" + std::to_string(d.servers[h.index].port));
        break;
    case Act::Realm: if (has(d.realms)) uri("acceptRealmInvite", "inviteID=" + d.realms[h.index].code); break;
    case Act::More: ui.page++; break;
    case Act::ZoomIn: zoom(1.4f); break;
    case Act::ZoomOut: zoom(1 / 1.4f); break;
    case Act::Recenter: ui.goal = {0, 0, ui.tab == 0 ? 1.2f : 1.f}; break;
    case Act::AddServer: ui.modal = Modal::AddServer; ui.field = 0; ui.input[0] = ui.input[1] = ""; break;
    case Act::RealmCode: ui.modal = Modal::RealmCode; ui.field = 0; ui.input[0] = ""; break;
    case Act::Field: ui.field = h.index; break;
    case Act::Key: if (ui.input[ui.field].size() < 64) ui.input[ui.field] += static_cast<char>(h.index); break;
    case Act::Del: if (!ui.input[ui.field].empty()) ui.input[ui.field].pop_back(); break;
    case Act::Cancel: ui.modal = Modal::None; break;
    case Act::Ok:
        if (ui.modal == Modal::RealmCode) {
            const std::string code = ui.input[0];
            if (!code.empty() && code.find_first_of(" :&=") == std::string::npos) {
                c.saveRealm = code; uri("acceptRealmInvite", "inviteID=" + code);
            }
        } else {
            std::string name = ui.input[0], addr = ui.input[1];
            if (name.empty() || addr.empty() || name.find(':') != std::string::npos ||
                addr.find(' ') != std::string::npos) break;
            if (addr.find(':') == std::string::npos) addr += ":19132";
            uri("", "addExternalServer=" + name + "|" + addr);
        }
        break;
    case Act::None: break;
    }
    return c;
}

// Tap on a button or body. Worlds, servers and realms first get a camera dive.
inline Cmd tap(Ui& ui, const Data& d, const Hit& h) {
    if (ui.dive >= 0) return {};
    if (h.act == Act::Create || h.act == Act::World || h.act == Act::Join || h.act == Act::Realm) {
        ui.dive = 0; ui.diveHit = h; ui.goal = {h.wx, h.wy, 7};
        return {};
    }
    return apply(ui, d, h);
}

// Advances animations; returns the launch command when a dive finishes.
inline Cmd step(Ui& ui, const Data& d, float dt) {
    const float k = 1 - std::exp(-dt * (ui.dive >= 0 ? 4.f : 7.f));
    ui.cam.x += (ui.goal.x - ui.cam.x) * k; ui.cam.y += (ui.goal.y - ui.cam.y) * k; ui.cam.z += (ui.goal.z - ui.cam.z) * k;
    ui.tabLine += (ui.tab - ui.tabLine) * (1 - std::exp(-dt * 12));
    ui.enter += dt;
    if (ui.dive >= 0 && (ui.dive += dt) >= 0.9f) {
        ui.dive = -1;
        return apply(ui, d, ui.diveHit);
    }
    return {};
}

// Drag to pan, pinch to zoom. Returns true when the release counts as a tap.
struct Gesture {
    struct Finger { int id; float x, y, x0, y0; };
    std::vector<Finger> f;
    bool moved = false;
    bool event(Ui& ui, int action, int id, float x, float y, float H) {
        const float u = H / 100;
        auto it = std::find_if(f.begin(), f.end(), [&](const Finger& p) { return p.id == id; });
        if (action == 0 || action == 5) {
            if (action == 0) f.clear(); else if (it != f.end()) f.erase(it);
            f.push_back({id, x, y, x, y});
            moved = f.size() > 1;
        } else if (action == 3) {
            f.clear();
        } else if (it != f.end() && action == 2) {
            if (std::hypot(x - it->x0, y - it->y0) > 2.5f * u) moved = true;
            const bool camera = ui.open && ui.modal == Modal::None && ui.dive < 0 && moved;
            if (camera && f.size() >= 2) {
                const Finger& o = it == f.begin() ? f[1] : f[0];
                const float before = std::hypot(it->x - o.x, it->y - o.y), after = std::hypot(x - o.x, y - o.y);
                if (before > u) ui.goal.z = ui.cam.z = std::clamp(ui.cam.z * after / before, 0.35f, 5.f);
            }
            if (camera) {
                const float share = f.size() >= 2 ? 0.5f : 1.f, s = share / (ui.cam.z * u);
                ui.goal.x = ui.cam.x = std::clamp(ui.cam.x - (x - it->x) * s, -110.f, 110.f);
                ui.goal.y = ui.cam.y = std::clamp(ui.cam.y - (y - it->y) * s, -70.f, 70.f);
            }
            it->x = x; it->y = y;
        } else if (it != f.end() && (action == 1 || action == 6)) {
            const bool wasTap = f.size() == 1 && !moved;
            f.erase(it);
            return wasTap;
        }
        return false;
    }
};

// Uniforms for the space shader.
struct Space { float org[4] = {0, 0, 1, 0}; float body[32][4] = {}; int n = 0; float fade = 1; };

class Scene {
public:
    std::vector<Vtx> v;
    std::vector<Hit> hits;
    Space space;

    void build(const Data& d, const Ui& ui, const Font& f, float W, float H, float t) {
        v.clear(); hits.clear(); font_ = &f; space = Space{}; bodies_.clear();
        u_ = std::min(H / 100.f, W / 170.f);
        const float u = u_;
        if (!ui.open) { button(W / 2 - 10 * u, 2 * u, 20 * u, 7 * u, "GVIDRA", Act::Toggle); return; }

        const float z = ui.cam.z, ppu = z * H / 100;
        space.org[0] = W / 2 - ui.cam.x * ppu; space.org[1] = H * 0.53f - ui.cam.y * ppu; space.org[2] = ppu;
        space.fade = std::min(1.f, ui.enter * 2.5f) * (ui.dive > 0.45f ? 1 - (ui.dive - 0.45f) / 0.45f : 1.f);
        // Places one shader body in world units, with its label and touch area.
        auto put = [&](float wx, float wy, float depth, float r, float kind, const std::string& name,
                       Act act, int index, float labelGap) {
            const float x = space.org[0] + wx * ppu, y = space.org[1] + wy * ppu, pr = r * ppu;
            bodies_.push_back({depth, {x, y, pr, kind}});
            if (act == Act::None) return;
            const float touch = std::max(pr, 4 * u);
            hits.push_back({x - touch, y - touch, 2 * touch, 2 * touch, act, index, wx, wy});
            text(x, y + labelGap * ppu + 3.2f * u, 2.7f * u, {0.93f, 0.95f, 1}, name, true, 0.12f);
        };
        std::string status;
        if (ui.tab == 0) {
            const int total = int(d.friends.size() + d.worlds.size()), pages = std::max(1, (total + 11) / 12);
            const int first = (ui.page % pages) * 12, count = std::min(12, total - first);
            space.org[3] = float(count);
            put(0, 0, 0, 9, 0.5f, "+ CREATE NEW WORLD", Act::Create, 0, -16);
            for (int k = 0; k < count; ++k) {
                int i = first + k;
                const bool pal = i < int(d.friends.size());  // friend planets exist only if there is data
                const float R = 22 + 10.f * k, a = k * 2.4f + 0.6f + t * 0.3f * std::pow(22 / R, 1.5f);
                const float r = 3.5f + 1.8f * rnd(i + 3);
                const std::string name = pal ? "FRIEND / " + d.friends[i].name : d.worlds[i - d.friends.size()].name;
                put(R * std::cos(a), R * std::sin(a) * 0.4f, std::sin(a), r, 1 + rnd(i + 11) * 0.99f, clip(name, 22),
                    pal ? Act::Friend : Act::World, pal ? i : i - int(d.friends.size()), r);
            }
            if (pages > 1) pill(W / 2, H - 10 * u, "NEXT SYSTEM", Act::More);
            status = std::to_string(total) + " WORLDS IN ORBIT";
        } else if (ui.tab == 1) {
            const int total = int(d.servers.size()), pages = std::max(1, (total + 29) / 30);
            const int first = (ui.page % pages) * 30;
            for (int k = 0; k < 30 && first + k < total; ++k) {
                const float s = 0.2f + 0.7f * frac(k * 0.618f + 0.15f), a = (k % 4) * 1.5708f + s * 5 + t * 0.03f;
                put(std::cos(a) * s * 75, std::sin(a) * s * 75 * 0.5f, 0, 1.3f, 3 + rnd(k) * 0.99f,
                    clip(d.servers[first + k].name, 20), Act::Join, first + k, k % 2 ? -6.f : 1.8f);
            }
            if (pages > 1) pill(W / 2 + 24 * u, H - 10 * u, "NEXT", Act::More);
            pill(W / 2, H - 10 * u, "+ ADD SERVER", Act::AddServer);
            status = std::to_string(total) + " SERVERS CHARTED";
        } else {
            put(0, 0, 0, 14, 4.5f, "", Act::None, 0, 0);
            const int n = std::min(12, int(d.realms.size()));
            for (int i = 0; i < n; ++i) {
                const float R = 50 + 5.f * (i % 4), a = i * 2.4f + 0.9f + t * 0.14f * std::pow(50 / R, 1.5f);
                put(R * std::cos(a), R * std::sin(a) * 0.34f, std::sin(a), 2.8f, 2 + rnd(i + 5) * 0.99f,
                    "REALM " + clip(d.realms[i].code, 12), Act::Realm, i, 3);
            }
            pill(W / 2 - 14 * u, H - 10 * u, "JOIN CODE", Act::RealmCode);
            pill(W / 2 + 14 * u, H - 10 * u, "OPEN REALMS", Act::Realms);
            status = n ? std::to_string(n) + " SAVED REALMS" : std::string("NO REALM SIGNAL");
        }
        std::stable_sort(bodies_.begin(), bodies_.end(), [](const Body& a, const Body& b) { return a.depth < b.depth; });
        for (const Body& b : bodies_) {
            if (space.n >= 32) break;
            std::copy(b.data, b.data + 4, space.body[space.n++]);
        }

        // Mission-control chrome.
        const Color white{1, 1, 1}, dim{0.62f, 0.67f, 0.76f};
        rect(0, 0, W, 11 * u, {0, 0, 0, 0.45f}); rect(0, 11 * u, W, 0.15f * u, {1, 1, 1, 0.18f});
        text(3 * u, 6 * u, 4.4f * u, white, "GVIDRA", false, 0.35f);
        text(3 * u, 9.2f * u, 1.9f * u, dim, "BY M4LYCH", false, 0.3f);
        const char* tabs[3] = {"WORLDS", "SERVERS", "REALMS"};
        for (int i = 0; i < 3; ++i) {
            const float x = W / 2 + (i - 1) * 27 * u;
            text(x, 7 * u, 2.9f * u, i == ui.tab ? white : dim, tabs[i], true, 0.3f);
            hits.push_back({x - 13 * u, 0, 26 * u, 11 * u, Act::Tab, i});
        }
        rect(W / 2 + (ui.tabLine - 1) * 27 * u - 9 * u, 10.5f * u, 18 * u, 0.55f * u, white);
        button(W - 27 * u, 2 * u, 17 * u, 7 * u, ui.cube ? "CUBE" : "SPHERE", Act::Mode);
        button(W - 9 * u, 2 * u, 7 * u, 7 * u, "X", Act::Toggle);
        char zoom[24];
        std::snprintf(zoom, sizeof zoom, "ZOOM %.1fX", z);
        text(3 * u, H - 7 * u, 2.2f * u, white, status, false, 0.18f);
        text(3 * u, H - 3 * u, 2 * u, dim, zoom, false, 0.18f);
        button(W - 30 * u, H - 10 * u, 7 * u, 7 * u, "-", Act::ZoomOut);
        button(W - 22 * u, H - 10 * u, 7 * u, 7 * u, "+", Act::ZoomIn);
        button(W - 14 * u, H - 10 * u, 12 * u, 7 * u, "RESET", Act::Recenter);
        const float bar = 9 * u * std::max(0.f, std::min(1.f, ui.dive * 3));  // letterbox while launching
        if (bar > 0) { hits.clear(); rect(0, 0, W, bar + 4 * u, {0, 0, 0, 1}); rect(0, H - bar, W, bar, {0, 0, 0, 1}); }
        if (ui.modal != Modal::None) modal(ui, W, H);
    }

private:
    struct Body { float depth; float data[4]; };
    std::vector<Body> bodies_;
    const Font* font_ = nullptr;
    float u_ = 1;
    static float frac(float x) { return x - std::floor(x); }
    static float rnd(int i) { return frac(std::sin(i * 12.9898f) * 43758.5453f); }
    static std::string clip(const std::string& s, size_t n) { return s.size() > n ? s.substr(0, n - 2) + ".." : s; }

    void vert(float x, float y, Color c, float u = 0.99902344f, float w = 0.99902344f) { v.push_back({x, y, u, w, c.r, c.g, c.b, c.a}); }
    void rect(float x, float y, float w, float h, Color c) {
        vert(x, y, c); vert(x + w, y, c); vert(x + w, y + h, c);
        vert(x, y, c); vert(x + w, y + h, c); vert(x, y + h, c);
    }
    void text(float x, float y, float size, Color c, const std::string& s, bool center, float tracking) {
        const float k = size * 1.15f / 40.f, gap = size * tracking;
        auto glyph = [&](unsigned char ch) -> const stbtt_bakedchar& {
            return font_->glyph[(ch < 32 || ch > 127 ? '?' : ch) - 32];
        };
        if (center) for (unsigned char ch : s) x -= (glyph(ch).xadvance * k + gap) / 2;
        for (unsigned char ch : s) {
            const auto& g = glyph(ch);
            const float x0 = x + g.xoff * k, y0 = y + g.yoff * k;
            const float x1 = x0 + (g.x1 - g.x0) * k, y1 = y0 + (g.y1 - g.y0) * k;
            const float u0 = g.x0 / 512.f, v0 = g.y0 / 512.f, u1 = g.x1 / 512.f, v1 = g.y1 / 512.f;
            vert(x0, y0, c, u0, v0); vert(x1, y0, c, u1, v0); vert(x1, y1, c, u1, v1);
            vert(x0, y0, c, u0, v0); vert(x1, y1, c, u1, v1); vert(x0, y1, c, u0, v1);
            x += g.xadvance * k + gap;
        }
    }
    // Hairline "ghost" button.
    void button(float x, float y, float w, float h, const std::string& s, Act a, int index = 0) {
        const float l = 0.18f * u_;
        const Color line{1, 1, 1, 0.55f};
        rect(x, y, w, h, {0.02f, 0.03f, 0.07f, 0.7f});
        rect(x, y, w, l, line); rect(x, y + h - l, w, l, line); rect(x, y, l, h, line); rect(x + w - l, y, l, h, line);
        text(x + w / 2, y + h / 2 + 0.9f * u_, 2.5f * u_, {1, 1, 1}, s, true, 0.18f);
        hits.push_back({x, y, w, h, a, index});
    }
    void pill(float cx, float y, const std::string& s, Act a) { button(cx - 12.5f * u_, y, 25 * u_, 7 * u_, s, a); }
    void modal(const Ui& ui, float W, float H) {
        const float u = u_;
        hits.clear();  // nothing behind the dialog is tappable
        rect(0, 0, W, H, {0, 0.005f, 0.02f, 0.94f});
        const bool srv = ui.modal == Modal::AddServer;
        text(W / 2, 7 * u, 3 * u, {1, 1, 1}, srv ? "ADD SERVER" : "JOIN REALM", true, 0.3f);
        for (int i = 0; i < (srv ? 2 : 1); ++i) {
            const std::string name = srv ? (i ? "ADDRESS:PORT  " : "NAME  ") : "INVITE CODE  ";
            button(W / 2 - 45 * u, (11 + 11 * i) * u, 90 * u, 9 * u,
                   name + ui.input[i] + (ui.field == i ? "_" : ""), Act::Field, i);
        }
        const char* rows[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm.:-", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM _"};
        for (int row = 0; row < 7; ++row) {
            const std::string keys = rows[row];
            for (size_t i = 0; i < keys.size(); ++i)
                button(W / 2 + (float(i) - keys.size() / 2.f) * 11 * u, (34 + 7.6f * row) * u, 10.4f * u, 7 * u,
                       std::string(1, keys[i]), Act::Key, keys[i]);
        }
        button(W / 2 - 40 * u, 89 * u, 24 * u, 8 * u, "CANCEL", Act::Cancel);
        button(W / 2 - 12 * u, 89 * u, 24 * u, 8 * u, "DELETE", Act::Del);
        button(W / 2 + 16 * u, 89 * u, 24 * u, 8 * u, "OK", Act::Ok);
    }
};
}  // namespace gv
