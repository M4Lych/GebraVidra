#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace dreams::offsets {

/// Verified Minecraft Bedrock 1.26.71 (arm64-v8a) libminecraftpe.so GNU Build ID.
inline constexpr std::string_view kExpectedBuildId = "fe42af0577971740c92ff18cd32978ef4287d824";

/// Verified RVAs from mcpe_26_71_functions_by_category.zip (libminecraftpe.so 1.26.71 arm64-v8a).
inline constexpr uintptr_t kSwappyGLSwap = 0x074D3B50;                    // swappy::SwappyGL::swap(void*, void*)
inline constexpr uintptr_t kInGamePlayScreenRender = 0x092ACC8C;          // InGamePlayScreen::render
inline constexpr uintptr_t kLevelTick = 0x0FC56110;                       // Level::tick()
inline constexpr uintptr_t kClientInstanceRequestLeaveGame = 0x090D1534;  // ClientInstance::requestLeaveGame(bool, bool)
inline constexpr uintptr_t kMinecraftGameCompleteServerStartup = 0x090117E4; // MinecraftGame::completeServerStartup(...)
inline constexpr uintptr_t kMainMenuGateEnter = 0x098813EC;               // MainMenu::Gate::enter()
inline constexpr uintptr_t kCohtmlViewLoadUrlImpl = 0x062AD564;           // cohtml::ViewImpl::LoadURLImpl(char const*, bool)
inline constexpr uintptr_t kCohtmlViewExecuteScript = 0x062BBBE8;         // cohtml::ViewImpl::ExecuteScript(char const*)
inline constexpr uintptr_t kCohtmlViewAdvance = 0x062B315C;               // cohtml::ViewImpl::Advance(double)
inline constexpr uintptr_t kMainActivityProcessIntentUriQuery = 0x07BC35C0; // Java_com_mojang_minecraftpe_MainActivity_nativeProcessIntentUriQuery
inline constexpr uintptr_t kLevelRendererRenderLevel = 0x0AD69980;          // LevelRenderer::renderLevel
inline constexpr uintptr_t kBgfxSetViewTransform = 0x135E50AC;              // bgfx::setViewTransform
inline constexpr uintptr_t kOptionsGetCameraPerspective = 0x0A6D4744;       // Options::getCameraPerspective

/// Case-insensitive verification of a 40-char GNU Build ID hex string against 1.26.71.
bool verifyBuildIdHex(std::string_view actualHex);

struct LoadedBinaryInfo {
    uintptr_t baseAddress = 0;
    std::string buildIdHex;
    bool buildIdMatches = false;
};

/// Inspects the currently loaded libminecraftpe.so ELF PT_NOTE section on Android.
/// On non-Android hosts returns an empty LoadedBinaryInfo with buildIdMatches = false.
LoadedBinaryInfo inspectLoadedLibMinecraftPe();

} // namespace dreams::offsets
