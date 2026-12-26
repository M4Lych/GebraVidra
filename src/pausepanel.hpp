#pragma once
namespace gvidra {
// Cosmetics panel drawn over the pause menu. The menu is recognised by a small
// coloured marker that GVidra adds to the pause screen's UI.
void pausePanelFrame(int width, int height);  // once per frame, on the GL thread
void resetPausePanel();
bool pausePanelTouch(int action, float x, float y);  // true when the panel used it
}  // namespace gvidra
