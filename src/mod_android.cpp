// GVidra - space themed play menu for LeviLauncher (Android arm64). Author: M4Lych
#define STB_TRUETYPE_IMPLEMENTATION
#include "scene.hpp"
#include "shader.hpp"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <link.h>
#include <sys/prctl.h>

#include <pl/Input.hpp>
#include <pl/Mod.hpp>
#include <pl/memory/Hook.hpp>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "GVidra", __VA_ARGS__)

namespace fs = std::filesystem;

namespace {

// Offsets valid ONLY for the 1.26.71 build below (taken from DreamsMenuPE). Other builds skip them.
constexpr const char* kBuildId = "fe42af0577971740c92ff18cd32978ef4287d824";
constexpr uintptr_t kInGameRender = 0x092ACC8C, kViewAdvance = 0x062B315C,
                    kExecuteScript = 0x062BBBE8, kUriQuery = 0x07BC35C0;

std::mutex gLock;  // guards gData, gUi, gHits, gTaps
gv::Data gData;
gv::Ui gUi;
std::vector<gv::Hit> gHits;
std::vector<std::pair<float, float>> gTaps;
gv::Gesture gGesture;
float gHeight = 720;
std::atomic<bool> gEnabled{false}, gScanning{false};
std::atomic<long long> gLastInGame{0};
std::atomic<const char*> gRoute{nullptr};
fs::path gModeFile, gRealmFile;
JavaVM* gVm = nullptr;
jobject gActivity = nullptr;

long long nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

// ---- local data ---------------------------------------------------------
void loadCom(const fs::path& worldsDir, gv::Data& out, std::set<std::string>& seen) {
    std::error_code ec;
    for (fs::directory_iterator it(worldsDir, ec), end; !ec && it != end; it.increment(ec)) {
        std::string name = readFile(it->path() / "levelname.txt");
        name = name.substr(0, name.find_first_of("\r\n"));
        const std::string id = it->path().filename().string();
        if (name.empty() || !seen.insert("w:" + id).second) continue;
        std::error_code tec;
        const auto time = fs::last_write_time(it->path() / "level.dat", tec);
        out.worlds.push_back({id, name, tec ? 0LL : static_cast<long long>(time.time_since_epoch().count())});
    }
    for (const auto& s : gv::parseServers(readFile(worldsDir.parent_path() / "minecraftpe/external_servers.txt")))
        if (seen.insert("s:" + s.host + ":" + std::to_string(s.port)).second) out.servers.push_back(s);
}

void scan() {
    if (gScanning.exchange(true)) return;
    std::thread([] {
        std::string pkg = readFile("/proc/self/cmdline");
        pkg = pkg.c_str();
        gv::Data found;
        std::set<std::string> seen;
        for (const std::string& root : {"/storage/emulated/0/Android/media/" + pkg,
                                        "/storage/emulated/0/Android/data/" + pkg,
                                        "/data/user/0/" + pkg, std::string("/storage/emulated/0/games")}) {
            std::error_code ec;
            fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
            for (int n = 0; !ec && it != end && n < 20000; it.increment(ec), ++n) {
                std::error_code dec;
                if (!it->is_directory(dec)) continue;
                if (it->path().filename() == "minecraftWorlds") {
                    loadCom(it->path(), found, seen);
                    it.disable_recursion_pending();
                } else if (it.depth() >= 8) {
                    it.disable_recursion_pending();
                }
            }
        }
        std::sort(found.worlds.begin(), found.worlds.end(),
                  [](const gv::World& a, const gv::World& b) { return a.mtime > b.mtime; });
        LOG("scan: %zu worlds, %zu servers", found.worlds.size(), found.servers.size());
        // Friend worlds: no verified data source on 26.71 yet, so the list stays empty (nothing drawn).
        std::istringstream saved(readFile(gRealmFile));
        for (std::string code; std::getline(saved, code);)
            if (!code.empty() && seen.insert("r:" + code).second) found.realms.push_back({code});
        std::lock_guard<std::mutex> l(gLock);
        gData = std::move(found);
        gScanning = false;
    }).detach();
}

// ---- game integration ---------------------------------------------------
struct Binary { uintptr_t base = 0; bool match = false; };

Binary findGame() {
    Binary b;
    dl_iterate_phdr([](dl_phdr_info* ph, size_t, void* data) -> int {
        if (!ph->dlpi_name || !std::strstr(ph->dlpi_name, "libminecraftpe.so")) return 0;
        auto* out = static_cast<Binary*>(data);
        out->base = ph->dlpi_addr;
        for (int i = 0; i < ph->dlpi_phnum; ++i) {
            const auto& seg = ph->dlpi_phdr[i];
            if (seg.p_type != PT_NOTE) continue;
            const auto* p = reinterpret_cast<const unsigned char*>(ph->dlpi_addr + seg.p_vaddr);
            const auto* end = p + seg.p_memsz;
            while (p + 12 <= end) {
                uint32_t h[3];
                std::memcpy(h, p, 12);
                const unsigned char* desc = p + 12 + ((h[0] + 3) & ~3u);
                if (desc + h[1] > end) break;
                if (h[2] == 3) {  // NT_GNU_BUILD_ID
                    std::string hex;
                    for (uint32_t k = 0; k < h[1]; ++k) {
                        hex += "0123456789abcdef"[desc[k] >> 4];
                        hex += "0123456789abcdef"[desc[k] & 15];
                    }
                    out->match = hex == kBuildId;
                }
                p = desc + ((h[1] + 3) & ~3u);
            }
        }
        return 1;
    }, &b);
    return b;
}

using UriFn = void (*)(JNIEnv*, jobject, jstring, jstring);
UriFn gUri = nullptr;

void cacheActivity() {
    JNIEnv* env = nullptr;
    if (!gVm || gActivity || gVm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) return;
    jclass cls = env->FindClass("com/mojang/minecraftpe/MainActivity");
    jfieldID field = cls ? env->GetStaticFieldID(cls, "mInstance", "Lcom/mojang/minecraftpe/MainActivity;") : nullptr;
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (field) {
        if (jobject a = env->GetStaticObjectField(cls, field)) gActivity = env->NewGlobalRef(a);
    }
}

void openUri(const std::string& host, const std::string& query) {
    if (!gUri || !gVm) { LOG("URI entry point unavailable"); return; }
    std::thread([host, query] {
        JNIEnv* env = nullptr;
        if (gVm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
        jstring h = env->NewStringUTF(host.c_str()), q = env->NewStringUTF(query.c_str());
        gUri(env, gActivity, h, q);
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->DeleteLocalRef(h);
        env->DeleteLocalRef(q);
        gVm->DetachCurrentThread();
    }).detach();
}

void (*gOrigInGame)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
void inGameDetour(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f, uintptr_t g, uintptr_t h) {
    gLastInGame = nowMs();
    gOrigInGame(a, b, c, d, e, f, g, h);
}

void (*gOrigAdvance)(void*, double);
void (*gExecute)(void*, const char*);
void advanceDetour(void* view, double time) {
    gOrigAdvance(view, time);
    if (const char* route = gRoute.exchange(nullptr)) {
        const std::string js = std::string("window.location.hash='") + route + "';";
        gExecute(view, js.c_str());
    }
}

void run(const gv::Cmd& c) {
    if (!c.saveRealm.empty()) std::ofstream(gRealmFile, std::ios::app) << c.saveRealm << '\n';
    switch (c.kind) {
    case gv::Cmd::Uri: openUri(c.host, c.query); break;
    // Without a matching build the overlay just closes and the vanilla menu is underneath.
    case gv::Cmd::CreateWorld: if (gExecute) gRoute = "/create-new-world"; break;
    case gv::Cmd::OpenPlay: if (gExecute) gRoute = "/play"; break;
    case gv::Cmd::SaveMode: std::ofstream(gModeFile) << (gUi.cube ? "cube" : "sphere"); break;
    case gv::Cmd::Rescan: scan(); break;
    case gv::Cmd::None: break;
    }
}

// ---- rendering ----------------------------------------------------------
struct Gl { EGLContext ctx = EGL_NO_CONTEXT; GLuint prog = 0, vao = 0, vbo = 0, tex = 0; GLint size = -1; gv::Font font{}; GLuint space = 0, empty = 0; } gGl;

GLuint link(const char* vs, const char* fsSrc) {
    const GLuint prog = glCreateProgram();
    for (auto [type, src] : {std::pair<GLenum, const char*>{GL_VERTEX_SHADER, vs}, {GL_FRAGMENT_SHADER, fsSrc}}) {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        glAttachShader(prog, s);
        glDeleteShader(s);
    }
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    return ok ? prog : 0;
}

void drawSpace(const gv::Space& sp, const gv::Ui& ui, float w, float h, float time) {
    auto loc = [](const char* n) { return glGetUniformLocation(gGl.space, n); };
    glUseProgram(gGl.space);
    glUniform2f(loc("u_res"), w, h);
    glUniform1f(loc("u_time"), time);
    glUniform1f(loc("u_fade"), sp.fade);
    glUniform1i(loc("u_tab"), ui.tab);
    glUniform1i(loc("u_cube"), ui.cube);
    glUniform1i(loc("u_n"), sp.n);
    glUniform4fv(loc("u_org"), 1, sp.org);
    glUniform4fv(loc("u_body"), 32, &sp.body[0][0]);
    glBindVertexArray(gGl.empty);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

bool initGl() {
    std::vector<unsigned char> atlas;
    std::string ttf = readFile("/system/fonts/Roboto-Regular.ttf");
    if (ttf.empty()) ttf = readFile("/system/fonts/DroidSans.ttf");
    if (ttf.empty() || !gv::bakeFont(reinterpret_cast<const unsigned char*>(ttf.data()), atlas, gGl.font)) return false;

    const char* vs = "#version 300 es\nlayout(location=0)in vec2 p;layout(location=1)in vec2 t;layout(location=2)in vec4 c;"
                     "uniform vec2 s;out vec2 uv;out vec4 col;void main(){uv=t;col=c;"
                     "gl_Position=vec4(p.x/s.x*2.0-1.0,1.0-p.y/s.y*2.0,0.0,1.0);}";
    const char* fsSrc = "#version 300 es\nprecision mediump float;in vec2 uv;in vec4 col;uniform sampler2D f;"
                        "out vec4 o;void main(){o=vec4(col.rgb,col.a*texture(f,uv).r);}";
    gGl.prog = link(vs, fsSrc);
    gGl.space = link(gv::kSpaceVs, gv::kSpaceFs);
    if (!gGl.prog || !gGl.space) return false;
    glGenVertexArrays(1, &gGl.empty);
    gGl.size = glGetUniformLocation(gGl.prog, "s");

    glGenVertexArrays(1, &gGl.vao);
    glGenBuffers(1, &gGl.vbo);
    glBindVertexArray(gGl.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gGl.vbo);
    const size_t offsets[3] = {offsetof(gv::Vtx, x), offsetof(gv::Vtx, u), offsetof(gv::Vtx, r)};
    for (GLuint i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, i == 2 ? 4 : 2, GL_FLOAT, GL_FALSE, sizeof(gv::Vtx), reinterpret_cast<void*>(offsets[i]));
    }
    glGenTextures(1, &gGl.tex);
    glBindTexture(GL_TEXTURE_2D, gGl.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 512, 512, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return true;
}

// Saves the game's GL state and restores it when destroyed.
struct StateGuard {
    static constexpr GLenum kCaps[5] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST};
    GLboolean caps[5], mask[4];
    GLint prog, vao, vbo, unit, tex, sampler, fbo, view[4], blend[4], eq[2], unpack[3], pbo;
    StateGuard() {
        for (int i = 0; i < 5; ++i) caps[i] = glIsEnabled(kCaps[i]);
        glGetBooleanv(GL_COLOR_WRITEMASK, mask);
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &vbo);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
        glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        glGetIntegerv(GL_VIEWPORT, view);
        glGetIntegerv(GL_BLEND_SRC_RGB, &blend[0]);
        glGetIntegerv(GL_BLEND_DST_RGB, &blend[1]);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &blend[2]);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &blend[3]);
        glGetIntegerv(GL_BLEND_EQUATION_RGB, &eq[0]);
        glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &eq[1]);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack[0]);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH, &unpack[1]);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    }
    ~StateGuard() {
        for (int i = 0; i < 5; ++i) caps[i] ? glEnable(kCaps[i]) : glDisable(kCaps[i]);
        glColorMask(mask[0], mask[1], mask[2], mask[3]);
        glUseProgram(prog);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBindTexture(GL_TEXTURE_2D, tex);
        glBindSampler(0, sampler);
        glActiveTexture(unit);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glViewport(view[0], view[1], view[2], view[3]);
        glBlendFuncSeparate(blend[0], blend[1], blend[2], blend[3]);
        glBlendEquationSeparate(eq[0], eq[1]);
        glPixelStorei(GL_UNPACK_ALIGNMENT, unpack[0]);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, unpack[1]);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, pbo);
    }
};

void frame(EGLDisplay display, EGLSurface surface) {
    char thread[16] = {};
    prctl(PR_GET_NAME, thread, 0, 0, 0);
    if (!std::strcmp(thread, "RenderThread") || !std::strncmp(thread, "hwui", 4) || !std::strcmp(thread, "main")) return;
    EGLint w = 0, h = 0;
    eglQuerySurface(display, surface, EGL_WIDTH, &w);
    eglQuerySurface(display, surface, EGL_HEIGHT, &h);
    if (w < 640 || h < 320) return;

    StateGuard guard;
    if (gGl.ctx != eglGetCurrentContext()) {
        gGl.ctx = eglGetCurrentContext();
        gGl.prog = 0;
        if (!initGl()) { LOG("GL init failed"); gGl.prog = 0; }
    }
    if (!gGl.prog) return;

    static gv::Scene scene;
    std::vector<gv::Cmd> commands;
    bool draw = false;
    gv::Ui view;
    float seconds = 0;
    {
        std::lock_guard<std::mutex> l(gLock);
        gHeight = float(h);
        static long long last = nowMs();
        const float dt = std::min(0.05f, (nowMs() - last) / 1000.f);
        last = nowMs();
        if (gUi.open) commands.push_back(gv::step(gUi, gData, dt));
        for (auto [x, y] : gTaps) {
            for (auto it = gHits.rbegin(); it != gHits.rend(); ++it) {
                if (x < it->x || y < it->y || x > it->x + it->w || y > it->y + it->h) continue;
                const gv::Hit hit = *it;
                commands.push_back(gv::tap(gUi, gData, hit));
                gHits.clear();  // layout is stale until rebuilt
                break;
            }
        }
        gTaps.clear();
        draw = gUi.open || nowMs() - gLastInGame > 500;  // hide the button while in a world
        if (draw) {
            static const long long start = nowMs();
            seconds = (nowMs() - start) / 1000.f;
            scene.build(gData, gUi, gGl.font, float(w), float(h), seconds);
            view = gUi;
            gHits = scene.hits;
        } else {
            gHits.clear();
        }
    }
    for (const auto& c : commands) run(c);
    if (!draw) return;

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    for (GLenum cap : StateGuard::kCaps) glDisable(cap);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (view.open) {
        glDisable(GL_BLEND);
        drawSpace(scene.space, view, float(w), float(h), seconds);
        glEnable(GL_BLEND);
    }
    glUseProgram(gGl.prog);
    glUniform2f(gGl.size, float(w), float(h));
    glBindTexture(GL_TEXTURE_2D, gGl.tex);
    glBindSampler(0, 0);
    glBindVertexArray(gGl.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gGl.vbo);
    glBufferData(GL_ARRAY_BUFFER, scene.v.size() * sizeof(gv::Vtx), scene.v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(scene.v.size()));
}

EGLBoolean (*gOrigSwap)(EGLDisplay, EGLSurface);
EGLBoolean swapDetour(EGLDisplay d, EGLSurface s) {
    if (gEnabled) frame(d, s);
    return gOrigSwap(d, s);
}

bool onTouch(const pl::input::TouchEvent& e) {
    static std::set<int> captured;
    if (!gEnabled) return false;
    std::lock_guard<std::mutex> l(gLock);
    const int action = e.action & 0xff;
    bool over = gUi.open;
    for (const auto& h : gHits)
        over = over || (e.x >= h.x && e.y >= h.y && e.x <= h.x + h.w && e.y <= h.y + h.h);
    if ((action == 0 || action == 5) && over) captured.insert(e.pointerId);
    if (!captured.count(e.pointerId)) return gUi.open;
    if (gGesture.event(gUi, action, e.pointerId, e.x, e.y, gHeight)) gTaps.emplace_back(e.x, e.y);
    if (action == 1 || action == 6) captured.erase(e.pointerId);
    if (action == 3) captured.clear();
    return true;
}

template <class F>
void hook(void* target, F detour, F* original) {
    if (target) {
        pl::memory::hook(target, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(original),
                         pl::memory::HookPriority::Normal);
    }
}

void install() {
    static bool done = false;
    if (done) return;
    done = true;

    const Binary game = findGame();
    void* mc = dlopen("libminecraftpe.so", RTLD_NOLOAD | RTLD_NOW);
    if (mc) gUri = reinterpret_cast<UriFn>(dlsym(mc, "Java_com_mojang_minecraftpe_MainActivity_nativeProcessIntentUriQuery"));
    if (game.match) {
        auto at = [&](uintptr_t rva) { return reinterpret_cast<void*>(game.base + rva); };
        if (!gUri) gUri = reinterpret_cast<UriFn>(game.base + kUriQuery);
        gExecute = reinterpret_cast<void (*)(void*, const char*)>(at(kExecuteScript));
        hook(at(kViewAdvance), &advanceDetour, &gOrigAdvance);
        hook(at(kInGameRender), &inGameDetour, &gOrigInGame);
    } else {
        LOG("unknown game build: vanilla-route shortcuts and in-world hiding are off");
    }
    void* egl = dlopen("libEGL.so", RTLD_NOW);
    hook(egl ? dlsym(egl, "eglSwapBuffers") : nullptr, &swapDetour, &gOrigSwap);
    pl::input::registerTouchCallback([](const pl::input::TouchEvent& e) -> bool { return onTouch(e); });
}

}  // namespace

class GVidraMod {
public:
    static GVidraMod& instance() {
        static GVidraMod mod;
        return mod;
    }
    bool load() {
        gVm = mSelf.getJavaVM();
        const fs::path config(mSelf.getConfigDir());
        std::error_code ec;
        fs::create_directories(config, ec);
        gModeFile = config / "mode.txt";
        gRealmFile = config / "realms.txt";
        gUi.cube = readFile(gModeFile).rfind("cube", 0) == 0;
        cacheActivity();
        return true;
    }
    bool enable() {
        cacheActivity();
        gEnabled = true;
        install();
        scan();
        LOG("GVidra enabled (by M4Lych)");
        return true;
    }
    bool disable() {
        gEnabled = false;
        return true;
    }

private:
    ll::mod::NativeMod& mSelf = *ll::mod::NativeMod::current();
};

PL_REGISTER_MOD(GVidraMod, GVidraMod::instance())
