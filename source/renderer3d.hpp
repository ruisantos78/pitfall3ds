#pragma once
#include <3ds.h>
#include <citro3d.h>
#include "types.hpp"
#include "models.hpp"

struct World;
struct Player;

class Renderer3D {
public:
    bool init();
    void shutdown();

    void renderTopScreen(const World& world, const Player& player, float slider3D);

    C3D_RenderTarget* targetLeft()  const { return m_targetLeft; }
    C3D_RenderTarget* targetRight() const { return m_targetRight; }
    uint32_t totalMeshVertices()    const { return m_models.totalVertices; }

private:
    void restore3DState();
    void bindMesh(const VboMesh& mesh);
    void drawMesh(const VboMesh& mesh, const C3D_Mtx& mv,
                  float tintR, float tintG, float tintB, float tintA,
                  bool unlit = false);
    void drawTexturedPlane(const C3D_Mtx& mv, float tintA);

    void renderEye(const World& world, const Player& player, float eyeIod, float fadeMult);
    void renderScreens(const World& world, const Player& player, const C3D_Mtx& view, float camZ, bool northFacing);
    void renderDynamicEntities(const World& world, const Player& player, const C3D_Mtx& view, float camZ);
    void renderTunnelCorridor(const World& world, const Player& player, const C3D_Mtx& view);
    void renderSkyCanopy(const World& world, const Player& player, const C3D_Mtx& view, float camZ, bool northFacing);
    void renderArms(const Player& player, float fadeMult);

    C3D_RenderTarget* m_targetLeft  = nullptr;
    C3D_RenderTarget* m_targetRight = nullptr;

    DVLB_s*         m_dvlb = nullptr;
    shaderProgram_s m_program;
    C3D_AttrInfo    m_attrInfo;
    C3D_BufInfo     m_bufInfo;

    int m_uLocProjection   = -1;
    int m_uLocModelView    = -1;
    int m_uLocLightVec     = -1;
    int m_uLocLightColor   = -1;
    int m_uLocAmbientColor = -1;
    int m_uLocTintColor    = -1;
    int m_uLocFogColor     = -1;
    int m_uLocFogParams    = -1;

    C3D_Tex m_warningTex;
    bool    m_hasWarningTex = false;

    ModelLibrary m_models;
    const Vtx3D* m_boundVbo = nullptr;
    float m_fadeMult = 1.0f;
};
