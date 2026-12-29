// Video loading screen. The video is compiled into libGVidra.so (see splash.cpp),
// so there is no file in the mod folder that could be swapped.
#pragma once
#include <cstdint>
#include <string>
namespace gvidra {
void startSplash(const std::string &path);  // prepares the decoders, playback starts on the first drawn frame
void playSplash();   // GL thread, every frame while the splash is on screen
int64_t splashTime();  // ms played; stands still while the game stalls
void drawStill(int width, int height);  // the last picture, if video fails
// GL thread. Draws the current frame everywhere except a centred hole of
// 2*holeX by 2*holeY pixels. False while there is nothing to show.
bool drawSplash(int width, int height, float holeX, float holeY);
bool splashFailed();  // drawStill() is used instead
void stopSplash();    // GL thread, frees everything
void resetSplash();   // the GL context was recreated
}  // namespace gvidra
