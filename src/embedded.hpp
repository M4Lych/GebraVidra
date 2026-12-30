#pragma once
#include <filesystem>
namespace gvidra {
// Writes the files built into the .so. builtin/ is refreshed, assets/ only filled in.
void extractBuiltin(const std::filesystem::path &modDir);
}
