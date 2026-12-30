#pragma once
#include <jni.h>
#include <filesystem>
namespace dreams {
bool startMenu(JavaVM *vm, const std::filesystem::path &modDir);  // call on the main thread
void stopMenu();
void requestOpen();
void setMenuEnabled(bool on);
void setTransitions(bool on);
}
