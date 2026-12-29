#pragma once
#include "gfx_backend.hpp"

struct World;
struct Player;

// Shared 3D scene renderer used by both Nintendo 3DS and WebAssembly/WebGL2.
namespace SceneRenderer {

void renderView(GfxBackend& gfx, const World& world, const Player& player,
                float eyeIod, float fadeMult, float aspect);

} // namespace SceneRenderer
