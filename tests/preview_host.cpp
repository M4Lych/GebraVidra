// Host tests + preview frame dump (rendered afterwards by preview.py with the real shader). Author: M4Lych
#define STB_TRUETYPE_IMPLEMENTATION
#include <cassert>
#include <fstream>
#include <iterator>
#include "../src/scene.hpp"
using namespace gv;

static std::ofstream out;
static void dump(const char* name, const Data& d, Ui ui, const Font& f, float t) {
    Scene s; s.build(d, ui, f, 1280, 720, t);
    out << name << ' ' << t << ' ' << s.space.fade << ' ' << ui.tab << ' ' << ui.cube << ' ' << s.space.n;
    for (float x : s.space.org) out << ' ' << x;
    for (auto& b : s.space.body) for (float x : b) out << ' ' << x;
    out << ' ' << s.v.size();
    for (const Vtx& p : s.v) out << ' ' << p.x << ' ' << p.y << ' ' << p.u << ' ' << p.v << ' ' << p.r << ' ' << p.g << ' ' << p.b << ' ' << p.a;
    out << '\n';
}

int main(int, char** argv) {
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<unsigned char> ttf((std::istreambuf_iterator<char>(in)), {}), atlas;
    Font f; const bool baked = bakeFont(ttf.data(), atlas, f); assert(baked); (void)baked;
    std::ofstream("atlas.raw", std::ios::binary).write(reinterpret_cast<char*>(atlas.data()), atlas.size());

    Data d;  // DEMO data for the preview only
    d.worlds = {{"a", "Survival"}, {"b", "Creative Lab"}, {"c", "Skyblock"}, {"e", "Redstone"}};
    d.friends = {{"Demo Friend"}};
    d.realms = {{"demo-alpha"}, {"demo-beta"}, {"demo-gamma"}};
    d.servers = parseServers("1:The Hive:geo.hivebedrock.network:19132:1\n2:My SMP:play.example.net:19133:2\nbroken\n");
    assert(d.servers.size() == 2 && d.servers[1].port == 19133);
    for (const char* n : {"Lobby", "Skywars", "Factions", "Parkour", "Anarchy", "Prison", "Minigames"})
        d.servers.push_back({n, "example.net", 19132});

    Ui ui; apply(ui, d, {0, 0, 0, 0, Act::Toggle, 0});
    assert(ui.open && ui.cam.z < 1);
    // drag is not a tap and pans; pinch zooms in
    for (int i = 0; i < 60; ++i) step(ui, d, 0.05f);
    Gesture g;
    g.event(ui, 0, 0, 300, 300, 720); g.event(ui, 2, 0, 400, 300, 720);
    assert(!g.event(ui, 1, 0, 400, 300, 720) && ui.cam.x < -5);
    g.event(ui, 0, 0, 500, 300, 720); g.event(ui, 5, 1, 700, 300, 720); g.event(ui, 2, 1, 900, 300, 720);
    assert(ui.cam.z > 1.5f);
    // launching waits for the camera dive
    showTab(ui, 0);
    assert(tap(ui, d, {0, 0, 0, 0, Act::World, 1}).kind == Cmd::None);
    Cmd c;
    for (int i = 0; i < 30 && c.kind == Cmd::None; ++i) c = step(ui, d, 0.05f);
    assert(c.query == "load=b" && !ui.open);

    out.open("frames.txt");
    auto at = [](int tab, bool cube) { Ui u; u.open = true; u.tab = tab; u.tabLine = float(tab); u.cube = cube; u.enter = 5; return u; };
    dump("worlds", d, at(0, false), f, 4);
    dump("servers", d, at(1, false), f, 4);
    dump("realms", d, at(2, false), f, 4);
    dump("worlds_cube", d, at(0, true), f, 4);
    Ui film; apply(film, d, {0, 0, 0, 0, Act::Toggle, 0});  // 12 fps cinematic tour
    for (int i = 0; i < 96; ++i) {
        if (i == 30) showTab(film, 1);
        if (i == 62) showTab(film, 2);
        step(film, d, 1 / 12.f);
        dump("film", d, film, f, 4 + i / 12.f);
    }
    std::puts("all tests passed");
}
