#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace gvidra {
// Every ".../com.mojang" folder the launcher uses (external, media, isolated versions).
std::vector<std::filesystem::path> gameFolders();
std::string packageName();
}
