cmake_minimum_required(VERSION 3.22)
project(DreamsGVidra LANGUAGES CXX ASM)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(preloader_android
  GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
  GIT_TAG cc08b40a31471d3e2dedb267f5f17b28da2b0604)
FetchContent_MakeAvailable(preloader_android)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
file(GLOB_RECURSE ASSET_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/assets/*)
add_custom_command(
  OUTPUT ${CMAKE_BINARY_DIR}/embedded.cpp
  COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tools/embed.py ${CMAKE_SOURCE_DIR}/assets ${CMAKE_BINARY_DIR}/embedded.cpp
  DEPENDS ${ASSET_FILES} ${CMAKE_SOURCE_DIR}/tools/embed.py)

file(GLOB SOURCES CONFIGURE_DEPENDS src/*.cpp src/dreams/*.cpp)
add_library(dreamsgvidra SHARED ${SOURCES} ${CMAKE_BINARY_DIR}/embedded.cpp)
target_include_directories(dreamsgvidra PRIVATE src)
target_include_directories(dreamsgvidra SYSTEM PRIVATE third_party)
target_compile_options(dreamsgvidra PRIVATE -O3 -Wall -fvisibility=hidden)
target_link_libraries(dreamsgvidra PRIVATE z android nlohmann_json::nlohmann_json preloader log EGL GLESv3 mediandk dl)
