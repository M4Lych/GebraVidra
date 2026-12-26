#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace gvidra {
// Rewrites one vanilla fog definition so air and weather fog start beyond the
// render distance. Water and lava stay as they are.
bool clearFog(std::string &json);
// Writes gfx_viewdistance to the game's options.txt (0 chunks = leave alone).
void applyViewDistance(const std::vector<std::filesystem::path> &gameFolders, int chunks);
}  // namespace gvidra
