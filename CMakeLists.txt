cmake_minimum_required(VERSION 3.22)
project(GVidra LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(preloader_android
  GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
  GIT_TAG cc08b40a31471d3e2dedb267f5f17b28da2b0604)
FetchContent_MakeAvailable(preloader_android)
add_library(GVidra SHARED src/mod.cpp src/assets.cpp src/render.cpp src/player.cpp
  src/library.cpp src/intro.cpp src/shader.cpp src/overlay.cpp src/gacha.cpp
  src/dlc.cpp src/gamefiles.cpp src/platform.cpp src/horizon.cpp src/marker.cpp src/dreams.cpp src/splash.cpp src/model3d.cpp)
target_compile_definitions(GVidra PRIVATE GVIDRA_SPLASH="${CMAKE_CURRENT_SOURCE_DIR}/assets/splash.mp4"
  GVIDRA_STILL="${CMAKE_CURRENT_SOURCE_DIR}/assets/splash_last.jpg")
set_source_files_properties(src/splash.cpp PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/splash.mp4;${CMAKE_CURRENT_SOURCE_DIR}/assets/splash_last.jpg")
target_compile_options(GVidra PRIVATE -O3 -Wall -fvisibility=hidden)
target_include_directories(GVidra SYSTEM PRIVATE third_party)
target_link_libraries(GVidra PRIVATE z android nlohmann_json::nlohmann_json preloader log EGL GLESv3 mediandk aaudio)
