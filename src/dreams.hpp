#pragma once
#include <jni.h>
#include <string>

namespace gvidra {
// The space Play screen: a WebView over the game's own world list.
void startDreams(JavaVM *vm);
void stopDreams();
// Stored inside GVidra's config.json under "dreams" (library.cpp).
std::string dreamsConfig();
void setDreamsConfig(const std::string &json);
}  // namespace gvidra
