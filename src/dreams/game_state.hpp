#pragma once
#include <cstdint>
namespace dreams {
// Detection taken from DreamsMenuPE (MIT, Lavish Thakur). Active only on the verified build.
bool installStateHooks();
bool inWorld();
bool takeOrePlay();  // true once when Ore UI loads its Play route
bool takeLeftWorld();  // true once after the player leaves a world
}
