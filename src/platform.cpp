#include "platform.hpp"
#include "common.hpp"

#include <fstream>

namespace gvidra {
namespace {
JavaVM *gVm = nullptr;
std::filesystem::path gMarker;
std::atomic<bool> gHealthy{false};
}  // namespace

void setJavaVm(JavaVM *vm) { gVm = vm; }

void openLink(const char *url) {
  if (!gVm) return;
  JNIEnv *env = nullptr;
  bool attached = false;
  if (gVm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) != JNI_OK) {
    if (gVm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
    attached = true;
  }
  if (env->PushLocalFrame(16) == 0) {
    auto ok = [env] {
      if (!env->ExceptionCheck()) return true;
      env->ExceptionClear();
      return false;
    };
    jclass thread = env->FindClass("android/app/ActivityThread");
    jobject app = ok() ? env->CallStaticObjectMethod(
        thread, env->GetStaticMethodID(thread, "currentApplication", "()Landroid/app/Application;"))
                       : nullptr;
    if (ok() && app) {
      jclass uriClass = env->FindClass("android/net/Uri");
      jobject uri = env->CallStaticObjectMethod(
          uriClass, env->GetStaticMethodID(uriClass, "parse", "(Ljava/lang/String;)Landroid/net/Uri;"),
          env->NewStringUTF(url));
      jclass intentClass = env->FindClass("android/content/Intent");
      jobject intent = env->NewObject(
          intentClass, env->GetMethodID(intentClass, "<init>", "(Ljava/lang/String;Landroid/net/Uri;)V"),
          env->NewStringUTF("android.intent.action.VIEW"), uri);
      env->CallObjectMethod(intent, env->GetMethodID(intentClass, "addFlags", "(I)Landroid/content/Intent;"),
                            0x10000000);  // new task
      if (ok()) {
        jclass context = env->FindClass("android/content/Context");
        env->CallVoidMethod(app, env->GetMethodID(context, "startActivity", "(Landroid/content/Intent;)V"),
                            intent);
      }
      if (!ok()) logLine("could not open %s", url);
    }
    env->PopLocalFrame(nullptr);
  }
  if (attached) gVm->DetachCurrentThread();
}

bool startGuard(const std::filesystem::path &modDir) {
  gMarker = modDir / "logs" / "unfinished_starts";
  int failed = 0;
  std::ifstream(gMarker) >> failed;
  std::ofstream(gMarker, std::ios::trunc) << failed + 1;
  return failed >= 2;
}

void markHealthy() {
  if (gHealthy.exchange(true) || gMarker.empty()) return;
  std::ofstream(gMarker, std::ios::trunc) << 0;
}
}  // namespace gvidra
