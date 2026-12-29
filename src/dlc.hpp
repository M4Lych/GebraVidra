#pragma once
// A DLC is a data-only folder, dlc/<id>/:
//   dlc.json               {"name", "author", "version"}
//   theme.json             {"palette": [[r,g,b] x 5]}
//   override/              UI files merged over the default
//   assets/                menu videos and photos
//   gacha.json, gacha/     main-menu gacha
//   content/resource_packs, behavior_packs, skin_packs, worlds, servers.txt
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace gvidra {
struct Palette { std::array<std::array<float, 3>, 5> rgb; };
std::vector<std::string> listDlc(const std::filesystem::path &modDir);
Palette loadPalette(const std::filesystem::path &dlcDir);
bool importDlc(const std::filesystem::path &zip, const std::filesystem::path &modDir,
               const std::string &id);
// Copies the active DLC's content into the game and takes back the previous one.
void installDlcContent(const std::filesystem::path &modDir, const std::filesystem::path &dlcDir);
}  // namespace gvidra
