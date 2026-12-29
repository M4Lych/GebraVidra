#pragma once
namespace gvidra {
void drawModel(int width, int height, float t);  // GL thread
void resetModel();  // the GL context was recreated
}  // namespace gvidra
