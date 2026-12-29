#pragma once
#include <3ds.h>
#include <citro3d.h>
#include "types.hpp"
#include "models.hpp"
#include "gfx_backend.hpp"

struct World;
struct Player;

// Nintendo 3DS stereoscopic renderer wrapping GfxBackend + shared SceneRenderer.
class Renderer3D {
public:
    bool init();
    void shutdown();

    void renderTopScreen(const World& world, const Player& player, float slider3D);

    C3D_RenderTarget* targetLeft()  const { return m_gfx.targetLeft(); }
    C3D_RenderTarget* targetRight() const { return m_gfx.targetRight(); }
    uint32_t totalMeshVertices()    const { return m_models.totalVertices; }

private:
    ModelLibrary m_models;
    GfxBackend   m_gfx;
};
