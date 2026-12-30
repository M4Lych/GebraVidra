#pragma once
#include <filesystem>
#include <string>
#include <utility>
namespace gvidra {
// Installs the packs, worlds and native parts of <modDir>/dlc/<id>. Empty id removes DLC packs.
void dlcApply(const std::filesystem::path &modDir, const std::string &id, bool allowNative);
std::pair<std::string, std::string> dlcMenu();  // css, js for the Dreams Menu page
std::string dlcStore();                         // JSON object kept for the active DLC
void saveDlcStore(const std::string &json);
}
// Interface for native DLC: export  extern "C" void dreams_dlc_init(const DreamsDlcApi *)
struct DreamsDlcApi {
  int version;  // 1
  const char *dlcDir;
  const char *gameDir;
  void (*log)(const char *message);
};
