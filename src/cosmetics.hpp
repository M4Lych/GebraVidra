#pragma once
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace gvidra {
// Client-side cosmetics added to the vanilla player model while the game loads.
// cosmetics/<category>/<name>.json lists coloured boxes on named bones.
extern const char *const kCategories[6];
void startCosmetics(const std::filesystem::path &modDir);
std::vector<std::string> cosmeticNames(int category);
std::string chosenCosmetic(int category);
void chooseCosmetic(int category, const std::string &name);  // "" = none
void cycleCosmetic(int category);
std::vector<std::filesystem::path> gameFolders();

bool anyCosmetic();
bool patchPlayerEntity(std::string &json);
std::string cosmeticGeometry();
std::string cosmeticControllers();
}  // namespace gvidra
