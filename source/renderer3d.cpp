#include "renderer3d.hpp"
#include "scene_renderer.hpp"
#include "world.hpp"
#include "player.hpp"
#include "vshader_shbin.h"
#include "warning_stripe_t3x.h"
#include <tex3ds.h>

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

static inline uint32_t rgbaToC3DClear(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
}

// ---------- GfxBackend (Nintendo 3DS / citro3d / PICA200) ----------

bool GfxBackend::init(ModelLibrary& models) {
    m_models = &models;

    m_targetLeft  = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    m_targetRight = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (!m_targetLeft || !m_targetRight) return false;

    C3D_RenderTargetSetOutput(m_targetLeft,  GFX_TOP, GFX_LEFT,  DISPLAY_TRANSFER_FLAGS);
    C3D_RenderTargetSetOutput(m_targetRight, GFX_TOP, GFX_RIGHT, DISPLAY_TRANSFER_FLAGS);

    m_dvlb = DVLB_ParseFile((u32*)vshader_shbin, vshader_shbin_size);
    if (!m_dvlb) return false;
    shaderProgramInit(&m_program);
    shaderProgramSetVsh(&m_program, &m_dvlb->DVLE[0]);

    m_uLocProjection   = shaderInstanceGetUniformLocation(m_program.vertexShader, "projection");
    m_uLocModelView    = shaderInstanceGetUniformLocation(m_program.vertexShader, "modelView");
    m_uLocLightVec     = shaderInstanceGetUniformLocation(m_program.vertexShader, "lightVec");
    m_uLocLightColor   = shaderInstanceGetUniformLocation(m_program.vertexShader, "lightColor");
    m_uLocAmbientColor = shaderInstanceGetUniformLocation(m_program.vertexShader, "ambientColor");
    m_uLocTintColor    = shaderInstanceGetUniformLocation(m_program.vertexShader, "tintColor");
    m_uLocFogColor     = shaderInstanceGetUniformLocation(m_program.vertexShader, "fogColor");
    m_uLocFogParams    = shaderInstanceGetUniformLocation(m_program.vertexShader, "fogParams");

    AttrInfo_Init(&m_attrInfo);
    AttrInfo_AddLoader(&m_attrInfo, 0, GPU_FLOAT, 3); // v0: pos
    AttrInfo_AddLoader(&m_attrInfo, 1, GPU_FLOAT, 3); // v1: normal
    AttrInfo_AddLoader(&m_attrInfo, 2, GPU_FLOAT, 4); // v2: color

    Tex3DS_Texture t3x = Tex3DS_TextureImport(warning_stripe_t3x, warning_stripe_t3x_size,
                                              &m_warningTex, nullptr, false);
    if (t3x) {
        Tex3DS_TextureFree(t3x);
        C3D_TexSetFilter(&m_warningTex, GPU_LINEAR, GPU_NEAREST);
        C3D_TexSetWrap(&m_warningTex, GPU_REPEAT, GPU_REPEAT);
        m_hasWarningTex = true;
    }

    return true;
}

void GfxBackend::shutdown() {
    if (m_hasWarningTex) {
        C3D_TexDelete(&m_warningTex);
        m_hasWarningTex = false;
    }
    if (m_dvlb) {
        shaderProgramFree(&m_program);
        DVLB_Free(m_dvlb);
        m_dvlb = nullptr;
    }
    if (m_targetRight) { C3D_RenderTargetDelete(m_targetRight); m_targetRight = nullptr; }
    if (m_targetLeft)  { C3D_RenderTargetDelete(m_targetLeft);  m_targetLeft  = nullptr; }
    m_models = nullptr;
}

void GfxBackend::restore3DState() {
    C3D_BindProgram(&m_program);
    C3D_SetAttrInfo(&m_attrInfo);

    C3D_TexBind(0, nullptr);
    C3D_TexEnv* env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, (GPU_TEVSRC)0, (GPU_TEVSRC)0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
    C3D_DirtyTexEnv(env);

    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    C3D_CullFace(GPU_CULL_BACK_CCW);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,
                   GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                   GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    // Reset extra TexEnv stages that citro2d might have configured
    for (int i = 1; i < 6; i++) {
        C3D_TexEnv* e = C3D_GetTexEnv(i);
        C3D_TexEnvInit(e);
        C3D_DirtyTexEnv(e);
    }

    m_boundVbo = nullptr;
}

void GfxBackend::beginTarget(C3D_RenderTarget* target, uint32_t clearColor) {
    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, clearColor, 0);
    C3D_FrameDrawOn(target);
    restore3DState();
}

void GfxBackend::endTarget() {
    C3D_FrameSplit(0);
}

void GfxBackend::setProjection(float fovDeg, float aspect, float nearZ, float farZ, float eyeIod) {
    C3D_Mtx proj;
    if (eyeIod != 0.0f) {
        Mtx_PerspStereoTilt(&proj, C3D_AngleFromDegrees(fovDeg), aspect, nearZ, farZ, eyeIod, 3.0f, false);
    } else {
        Mtx_PerspTilt(&proj, C3D_AngleFromDegrees(fovDeg), aspect, nearZ, farZ, false);
    }
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, m_uLocProjection, &proj);
}

void GfxBackend::setLighting(float lx, float ly, float lz,
                             float lr, float lg, float lb,
                             float ar, float ag, float ab,
                             float fr, float fg, float fb) {
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocLightVec,     lx, ly, lz, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocLightColor,   lr, lg, lb, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocAmbientColor, ar, ag, ab, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocFogColor,     fr, fg, fb, 1.0f);
}

void GfxBackend::setDepthTest(bool enabled, bool writeDepth) {
    if (enabled) {
        C3D_DepthTest(true, GPU_GREATER, writeDepth ? GPU_WRITE_ALL : GPU_WRITE_COLOR);
    } else {
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    }
}

void GfxBackend::bindMesh(const VboMesh& mesh) {
    if (m_boundVbo == mesh.vbo) return;
    BufInfo_Init(&m_bufInfo);
    BufInfo_Add(&m_bufInfo, mesh.vbo, sizeof(Vtx3D), 3, 0x210);
    C3D_SetBufInfo(&m_bufInfo);
    m_boundVbo = mesh.vbo;
}

void GfxBackend::drawMesh(const VboMesh& mesh, const GfxMtx& mv,
                          float tintR, float tintG, float tintB, float tintA,
                          bool unlit) {
    if (!mesh.valid()) return;
    bindMesh(mesh);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, m_uLocModelView, &mv);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocTintColor,
                  tintR * m_fadeMult, tintG * m_fadeMult, tintB * m_fadeMult, tintA);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocFogParams,
                  26.0f, 1.0f / 68.0f, unlit ? 1.0f : 0.0f, 0.0f);
    C3D_DrawArrays(GPU_TRIANGLES, 0, mesh.vertexCount);
}

void GfxBackend::drawTexturedPlane(const GfxMtx& mv, float tintA) {
    if (!m_hasWarningTex || !m_models->unitPlane.valid()) return;
    bindMesh(m_models->unitPlane);

    C3D_TexBind(0, &m_warningTex);
    C3D_TexEnv* env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, (GPU_TEVSRC)0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
    C3D_DirtyTexEnv(env);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);

    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, m_uLocModelView, &mv);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocTintColor,
                  m_fadeMult, m_fadeMult, m_fadeMult, tintA);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocFogParams,
                  26.0f, 1.0f / 68.0f, 1.0f, 0.0f);
    C3D_DrawArrays(GPU_TRIANGLES, 0, m_models->unitPlane.vertexCount);

    // Restore untextured vertex-color mode (prevents arm flicker on PICA200)
    C3D_TexBind(0, nullptr);
    C3D_TexEnv* envRestore = C3D_GetTexEnv(0);
    C3D_TexEnvInit(envRestore);
    C3D_TexEnvSrc(envRestore, C3D_Both, GPU_PRIMARY_COLOR, (GPU_TEVSRC)0, (GPU_TEVSRC)0);
    C3D_TexEnvFunc(envRestore, C3D_Both, GPU_REPLACE);
    C3D_DirtyTexEnv(envRestore);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
}

// ---------- Renderer3D ----------

bool Renderer3D::init() {
    if (!m_models.init()) return false;
    if (!m_gfx.init(m_models)) {
        m_models.destroy();
        return false;
    }
    return true;
}

void Renderer3D::shutdown() {
    m_gfx.shutdown();
    m_models.destroy();
}

void Renderer3D::renderTopScreen(const World& world, const Player& player, float slider3D) {
    float fadeMult = player.deathFadeFactor();
    float iod = slider3D * 0.12f;

    bool underground = player.inTunnel || player.y < -6.5f;
    uint8_t cr = underground ? 0x16 : 0x38;
    uint8_t cg = underground ? 0x10 : 0x88;
    uint8_t cb = underground ? 0x0A : 0xC8;
    uint32_t clearCol = rgbaToC3DClear((uint8_t)(cr * fadeMult),
                                       (uint8_t)(cg * fadeMult),
                                       (uint8_t)(cb * fadeMult), 255);

    // Left eye pass
    m_gfx.beginTarget(m_gfx.targetLeft(), clearCol);
    SceneRenderer::renderView(m_gfx, world, player, -iod, fadeMult, C3D_AspectRatioTop);
    m_gfx.endTarget();

    // Right eye pass (skip when 3D slider is at 0 for maximum speed)
    if (iod > 0.0f) {
        m_gfx.beginTarget(m_gfx.targetRight(), clearCol);
        SceneRenderer::renderView(m_gfx, world, player, iod, fadeMult, C3D_AspectRatioTop);
        m_gfx.endTarget();
    }
}
