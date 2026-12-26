cmake_minimum_required(VERSION 3.22)
project(GVidra LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(preloader_android
  GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
  GIT_TAG cc08b40a31471d3e2dedb267f5f17b28da2b0604)
FetchContent_MakeAvailable(preloader_android)
add_library(GVidra SHARED src/mod.cpp src/render.cpp src/player.cpp src/library.cpp src/assets.cpp src/intro.cpp src/shader.cpp src/theme.cpp src/platform.cpp src/fco.cpp src/horizon.cpp src/cosmetics.cpp src/pausepanel.cpp)
target_compile_options(GVidra PRIVATE -O3 -Wall -fvisibility=hidden)
target_include_directories(GVidra SYSTEM PRIVATE third_party)
target_link_libraries(GVidra PRIVATE z android nlohmann_json::nlohmann_json preloader log EGL GLESv3 mediandk)
