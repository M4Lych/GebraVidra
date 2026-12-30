#pragma once
#include <string>
namespace dreams {
std::string menuData(const std::string &configJson);  // argument of window.setW()
// spec: template|name|mode|difficulty|generator|cheats|seed|key=0,key=1  -> new world id or ""
std::string createWorld(const std::string &spec);
std::string pingServer(const std::string &host, const std::string &port);  // raw MOTD or ""
}
