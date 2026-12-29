#pragma once
#include <filesystem>

namespace gvidra {
// Main-menu gacha defined by the active DLC (gacha.json). The start screen is
// recognised by a small marker that GVidra adds to its UI.
void startGacha(const std::filesystem::path &modDir, const std::filesystem::path &dlcDir);
void gachaFrame(int width, int height);  // GL thread
void resetGacha();
bool gachaTouch(int action, float x, float y);
}  // namespace gvidra
