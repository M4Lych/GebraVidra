// Video loading screen. The video is compiled into libGVidra.so (see splash.cpp),
// so there is no file in the mod folder that could be swapped.
#pragma once
namespace gvidra {
void startSplash();  // prepares the decoders, playback starts on the first drawn frame
void playSplash();   // GL thread, every frame while the splash is on screen
// GL thread. Draws the current frame everywhere except a centred hole of
// 2*holeX by 2*holeY pixels. False while there is nothing to show.
bool drawSplash(int width, int height, float holeX, float holeY);
bool splashFailed();  // the old opening animation is used instead
void stopSplash();    // GL thread, frees everything
void resetSplash();   // the GL context was recreated
}  // namespace gvidra
