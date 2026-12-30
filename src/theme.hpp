#pragma once
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace gvidra {
// A theme pack ("DLC") is a data-only folder in themes/<name>/ that may hold:
//   override/  UI files and textures     assets/  videos, photos, loading.mp4
//   theme.json {"palette": [[r,g,b] x5]}
struct Palette { std::array<std::array<float, 3>, 5> rgb; };
std::vector<std::string> listThemes(const std::filesystem::path &modDir);
Palette loadPalette(const std::filesystem::path &themeDir);
bool importTheme(const std::filesystem::path &zip, const std::filesystem::path &modDir,
                 const std::string &name);
}  // namespace gvidra
