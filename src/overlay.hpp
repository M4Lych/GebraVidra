#pragma once
#include "scene.hpp"

#include <GLES3/gl3.h>

namespace gvidra {
// Draws over the finished frame and puts the game's GL state back.
void drawMesh(const scene::Mesh &mesh, int width, int height);
void drawMeshHere(const scene::Mesh &mesh, int width, int height);  // current target
void drawImage(GLuint texture, float x, float y, float w, float h, int width, int height);
void resetOverlay();
}  // namespace gvidra
