cmake_minimum_required(VERSION 3.22)
project(GVidra LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)

include(FetchContent)
FetchContent_Declare(preloader
  GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
  GIT_TAG cc08b40a31471d3e2dedb267f5f17b28da2b0604)
FetchContent_MakeAvailable(preloader)

add_library(gvidra SHARED src/mod_android.cpp)
target_include_directories(gvidra SYSTEM PRIVATE third_party)
target_link_libraries(gvidra PRIVATE preloader android log dl EGL GLESv3)
target_link_options(gvidra PRIVATE -Wl,-z,max-page-size=16384)
