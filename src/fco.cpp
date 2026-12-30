#include "fco.hpp"
#include "common.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace gvidra {
namespace {
std::vector<fs::path> gFiles;

nlohmann::ordered_json readConfig(const fs::path &file) {
  std::ifstream in(file);
  return in ? nlohmann::ordered_json::parse(in, nullptr, false, true) : nlohmann::ordered_json();
}
bool isSwitchList(const fs::path &file) {
  const auto j = readConfig(file);
  if (!j.is_object()) return false;
  int switches = 0;
  for (auto &[name, value] : j.items()) switches += value.is_boolean();
  return switches >= 5;
}
}  // namespace

// Different builds keep the file in different places, so look for all of them.
void fcoLocate(const fs::path &modDir) {
  gFiles.clear();
  std::error_code ec;
  const fs::path roots[] = {modDir.parent_path(),
                            modDir.parent_path().parent_path(),
                            "/storage/emulated/0/Android/data/org.levimc.launcher",
                            "/storage/emulated/0/Android/media/org.levimc.launcher",
                            "/storage/emulated/0/games", "/sdcard/games"};
  for (const auto &root : roots) {
    int visited = 0;
    ec.clear();
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end && visited < 40000; it.increment(ec), ++visited) {
      std::error_code e;
      if (it.depth() > 8) it.disable_recursion_pending();
      const auto &p = it->path();
      if (p.extension() != ".json" || p.filename() == "manifest.json" ||
          p.string().find("ForceCloseOreUI") == std::string::npos)
        continue;
      bool known = false;
      for (auto &f : gFiles) known |= fs::equivalent(f, p, e);
      if (!known && isSwitchList(p)) {
        gFiles.push_back(p);
        logLine("ForceCloseOreUI config at %s", p.c_str());
      }
    }
  }
}

FcoState fcoState() {
  FcoState state;
  for (const auto &file : gFiles) {
    const auto j = readConfig(file);
    if (!j.is_object()) continue;
    state.found = true;
    ++state.files;
    for (auto &[name, value] : j.items())
      if (value.is_boolean()) {
        ++state.total;
        state.json += !value.get<bool>();
      }
  }
  return state;
}

bool fcoSetAll(bool oreUi) {
  bool any = false;
  for (const auto &file : gFiles) {
    auto j = readConfig(file);
    if (!j.is_object()) continue;
    for (auto &[name, value] : j.items())
      if (value.is_boolean()) value = oreUi;
    const fs::path temp = file.string() + ".gvidra";
    std::ofstream(temp, std::ios::trunc) << j.dump(4);
    std::error_code ec;
    fs::rename(temp, file, ec);
    any |= !ec;
    logLine("ForceCloseOreUI: %s -> %s%s", file.c_str(), oreUi ? "Ore UI" : "JSON", ec ? " FAILED" : "");
  }
  return any;
}
}  // namespace gvidra
