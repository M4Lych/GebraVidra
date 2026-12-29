#!/bin/sh
# Compiles libGVidra.so for arm64. Needs the Android NDK, CMake and Ninja.
set -e
cd "$(dirname "$0")/.."
NDK="${ANDROID_NDK:-${ANDROID_NDK_LATEST_HOME:-$ANDROID_NDK_HOME}}"
[ -d "$NDK" ] || { echo "Set ANDROID_NDK to your NDK folder"; exit 1; }
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release
cmake --build build --target GVidra
