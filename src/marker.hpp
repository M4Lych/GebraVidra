#pragma once
// Some UI screens carry a tiny coloured dot (added while the game loads). Seeing
// it tells the native side which screen is open.
namespace gvidra {
void markerFrame(int width, int height);  // once per frame, GL thread
void resetMarkers();
bool startScreenOpen();
bool worldScreenOpen();

// Where the game's "Create New World" button is, in surface pixels from the top.
struct ButtonSpot { float x, y, surfaceW, surfaceH; };
void findCreateButton(int attempt);       // start looking; each attempt taps elsewhere
int pollCreateButton(ButtonSpot &spot);   // 0 still looking, 1 found, -1 not there
}  // namespace gvidra
