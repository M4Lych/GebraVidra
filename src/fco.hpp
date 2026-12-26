#pragma once
// Talks to ForceCloseOreUI (by QYCottage) through its own config files only.
// In them false = the screen uses the classic JSON UI, true = Ore UI.
#include <filesystem>

namespace gvidra {
struct FcoState { bool found = false; int json = 0, total = 0, files = 0; };
void fcoLocate(const std::filesystem::path &modDir);
FcoState fcoState();
bool fcoSetAll(bool oreUi);
}  // namespace gvidra
