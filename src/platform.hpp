#pragma once
#include <jni.h>
#include <filesystem>

namespace gvidra {
void openLink(const char *url);
void setJavaVm(JavaVM *vm);
// Crash guard: two starts in a row that never got going switch on safe mode.
bool startGuard(const std::filesystem::path &modDir);
void markHealthy();
}  // namespace gvidra
