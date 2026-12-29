#pragma once
#include <filesystem>
#include <vector>

namespace gvidra {
// Every "games/com.mojang" folder the launcher uses.
std::vector<std::filesystem::path> gameFolders();
}  // namespace gvidra
