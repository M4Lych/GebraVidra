#pragma once
#include <vector>
namespace gvidra {
struct Ripple { float x, y, age; };  // age 0..1, y measured from the top
void startTouch();  // listens for taps (effects, and blocking during loading)
void beginIntro();
bool introActive();
void introVideoFinished();
void endIntro(const char *why);
void updateIntro(bool menuReady);  // once per frame
float introShade();                // black overlay for fades, 0..1
std::vector<Ripple> ripples();
}  // namespace gvidra
