#pragma once
namespace gvidra {
// Detects the vanilla JSON-UI Play screen through a 4x4 marker added to it.
void screenMarkerFrame(int width, int height);  // once per frame, GL thread
bool playScreenVisible();
}
