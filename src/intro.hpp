#pragma once
#include <string>
#include <vector>
namespace gvidra {
struct Ripple { float x, y, age; };  // age 0..1, y measured from the top
void startTouch();  // listens for taps (effects, gacha, blocking while loading)
void beginIntro(const std::string &splashFile);
bool introActive();
void drawIntroFrame(int width, int height, bool menuReady);  // GL thread
float introShade();  // black overlay for fades, 0..1
std::vector<Ripple> ripples();
}  // namespace gvidra
