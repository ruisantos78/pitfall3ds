#pragma once
#include <cstdint>
#include "gfx_math.hpp"
#include "voxel_mesh.hpp"
#include "models.hpp"

// Thin GPU abstraction shared between citro3d (Nintendo 3DS) and WebGL2 (WebAssembly).
class GfxBackend {
public:
    void setProjection(float fovDeg, float aspect, float nearZ, float farZ, float eyeIod);
    void setLighting(float lx, float ly, float lz,
                     float lr, float lg, float lb,
                     float ar, float ag, float ab,
                     float fr, float fg, float fb);
    void setFadeMult(float fadeMult) { m_fadeMult = fadeMult; }
    void setDepthTest(bool enabled, bool writeDepth);

    void drawMesh(const VboMesh& mesh, const GfxMtx& mv,
                  float tintR, float tintG, float tintB, float tintA,
                  bool unlit = false);
    void drawTexturedPlane(const GfxMtx& mv, float tintA);

    const ModelLibrary& models() const { return *m_models; }

#ifdef __3DS__
    bool init(ModelLibrary& models);
    void shutdown();
    void restore3DState();
    void beginTarget(C3D_RenderTarget* target, uint32_t clearColor);
    void endTarget();

    C3D_RenderTarget* targetLeft()  const { return m_targetLeft; }
    C3D_RenderTarget* targetRight() const { return m_targetRight; }
#else
    bool init(ModelLibrary& models);
    void shutdown(ModelLibrary& models);
    void beginFrame(int width, int height, float r, float g, float b);
    bool uploadMesh(VboMesh& mesh);
    void deleteMesh(VboMesh& mesh);
#endif

private:
    ModelLibrary* m_models = nullptr;
    float m_fadeMult = 1.0f;

#ifdef __3DS__
    void bindMesh(const VboMesh& mesh);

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
    const Vtx3D* m_boundVbo = nullptr;
#else
    uint32_t m_program = 0;
    int m_uProjection   = -1;
    int m_uModelView    = -1;
    int m_uLightVec     = -1;
    int m_uLightColor   = -1;
    int m_uAmbientColor = -1;
    int m_uTintColor    = -1;
    int m_uFogColor     = -1;
    int m_uFogParams    = -1;
    int m_uUseTex       = -1;
    int m_uTexSampler   = -1;

    uint32_t m_warningTex = 0;
    uint32_t m_boundGpuHandle = 0;
    bool     m_hasTex = false;
#endif
};
