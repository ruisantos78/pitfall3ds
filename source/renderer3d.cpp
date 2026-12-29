#include "renderer3d.hpp"
#include "world.hpp"
#include "player.hpp"
#include "vshader_shbin.h"
#include "warning_stripe_t3x.h"
#include <tex3ds.h>
#include <cmath>
#include <cstring>

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

static inline uint32_t rgbaToC3DClear(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
}

bool Renderer3D::init() {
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

    if (!m_models.init()) return false;

    // Load tex3ds warning stripe texture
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

void Renderer3D::shutdown() {
    if (m_hasWarningTex) {
        C3D_TexDelete(&m_warningTex);
        m_hasWarningTex = false;
    }
    m_models.destroy();
    if (m_dvlb) {
        shaderProgramFree(&m_program);
        DVLB_Free(m_dvlb);
        m_dvlb = nullptr;
    }
    if (m_targetRight) { C3D_RenderTargetDelete(m_targetRight); m_targetRight = nullptr; }
    if (m_targetLeft)  { C3D_RenderTargetDelete(m_targetLeft);  m_targetLeft  = nullptr; }
}

void Renderer3D::restore3DState() {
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

void Renderer3D::bindMesh(const VboMesh& mesh) {
    if (m_boundVbo == mesh.vbo) return;
    BufInfo_Init(&m_bufInfo);
    BufInfo_Add(&m_bufInfo, mesh.vbo, sizeof(Vtx3D), 3, 0x210);
    C3D_SetBufInfo(&m_bufInfo);
    m_boundVbo = mesh.vbo;
}

void Renderer3D::drawMesh(const VboMesh& mesh, const C3D_Mtx& mv,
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

void Renderer3D::drawTexturedPlane(const C3D_Mtx& mv, float tintA) {
    if (!m_hasWarningTex || !m_models.unitPlane.valid()) return;
    bindMesh(m_models.unitPlane);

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
    C3D_DrawArrays(GPU_TRIANGLES, 0, m_models.unitPlane.vertexCount);

    // Restore untextured vertex-color mode
    C3D_TexBind(0, nullptr);
    C3D_TexEnv* envRestore = C3D_GetTexEnv(0);
    C3D_TexEnvInit(envRestore);
    C3D_TexEnvSrc(envRestore, C3D_Both, GPU_PRIMARY_COLOR, (GPU_TEVSRC)0, (GPU_TEVSRC)0);
    C3D_TexEnvFunc(envRestore, C3D_Both, GPU_REPLACE);
    C3D_DirtyTexEnv(envRestore);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
}

static inline C3D_Mtx makeBoxMV(const C3D_Mtx& view, float x, float y, float z,
                                float sx, float sy, float sz,
                                float rx = 0.0f, float ry = 0.0f, float rz = 0.0f) {
    C3D_Mtx mv;
    Mtx_Copy(&mv, &view);
    Mtx_Translate(&mv, x, y, z, true);
    if (ry != 0.0f) Mtx_RotateY(&mv, ry, true);
    if (rx != 0.0f) Mtx_RotateX(&mv, rx, true);
    if (rz != 0.0f) Mtx_RotateZ(&mv, rz, true);
    Mtx_Scale(&mv, sx, sy, sz);
    return mv;
}

void Renderer3D::renderTopScreen(const World& world, const Player& player, float slider3D) {
    m_fadeMult = player.deathFadeFactor();
    float iod = slider3D * 0.12f;

    bool underground = player.inTunnel || player.y < -6.5f;
    uint8_t cr = underground ? 0x16 : 0x38;
    uint8_t cg = underground ? 0x10 : 0x88;
    uint8_t cb = underground ? 0x0A : 0xC8;
    uint32_t clearCol = rgbaToC3DClear((uint8_t)(cr * m_fadeMult),
                                       (uint8_t)(cg * m_fadeMult),
                                       (uint8_t)(cb * m_fadeMult), 255);

    // Left eye pass
    C3D_RenderTargetClear(m_targetLeft, C3D_CLEAR_ALL, clearCol, 0);
    C3D_FrameDrawOn(m_targetLeft);
    renderEye(world, player, -iod, m_fadeMult);
    C3D_FrameSplit(0);

    // Right eye pass (skip when 3D slider is at 0 for maximum speed)
    if (iod > 0.0f) {
        C3D_RenderTargetClear(m_targetRight, C3D_CLEAR_ALL, clearCol, 0);
        C3D_FrameDrawOn(m_targetRight);
        renderEye(world, player, iod, m_fadeMult);
        C3D_FrameSplit(0);
    }
}

void Renderer3D::renderEye(const World& world, const Player& player, float eyeIod, float fadeMult) {
    restore3DState();

    // Native tilted stereoscopic perspective projection for 3DS top screen
    C3D_Mtx proj;
    Mtx_PerspStereoTilt(&proj, C3D_AngleFromDegrees(player.fov), C3D_AspectRatioTop,
                        0.2f, 95.0f, eyeIod, 3.0f, false);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, m_uLocProjection, &proj);

    // Camera view matrix (matches Three.js right-handed space)
    C3D_Mtx view;
    Mtx_Identity(&view);
    Mtx_RotateZ(&view, -player.camRotZ, true);
    Mtx_RotateX(&view, -player.camRotX, true);
    Mtx_RotateY(&view, -player.camRotY, true);
    Mtx_Translate(&view, 0.0f, -player.camY, -player.z, true);

    bool underground = player.inTunnel || player.y < -6.5f;
    if (underground) {
        // Warm tunnel torch lighting
        C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocLightVec,     0.35f, 0.80f, 0.48f, 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocLightColor,   0.78f, 0.62f, 0.42f, 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocAmbientColor, 0.50f, 0.38f, 0.25f, 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocFogColor,     0.086f * fadeMult, 0.063f * fadeMult, 0.039f * fadeMult, 1.0f);
    } else {
        // Bright Atari jungle sunlight
        C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocLightVec,     0.38f, 0.78f, 0.50f, 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocLightColor,   0.58f, 0.56f, 0.48f, 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocAmbientColor, 0.58f, 0.62f, 0.56f, 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocFogColor,     0.56f * fadeMult, 0.72f * fadeMult, 0.78f * fadeMult, 1.0f);
    }

    bool northFacing = (player.targetRotY == 0.0f);
    renderScreens(world, player, view, player.z, northFacing);
    renderDynamicEntities(world, player, view, player.z);
    renderTunnelCorridor(world, player, view);
    renderSkyCanopy(world, player, view, player.z, northFacing);
    renderArms(player, fadeMult);
}

void Renderer3D::renderScreens(const World& world, const Player& player,
                               const C3D_Mtx& view, float camZ, bool northFacing) {
    float facingDir = northFacing ? -1.0f : 1.0f;
    bool showSurface = (!player.inTunnel || player.climbing != 0 || player.y > -4.0f);
    bool showTunnel  = (player.inTunnel || player.climbing != 0 || player.y < -1.0f);

    for (int i = 0; i < MAX_ACTIVE_SCREENS; i++) {
        const ScreenSlot& sc = world.screens[i];
        if (!sc.active) continue;
        float midZ = 0.5f * (sc.startZ + sc.endZ);

        // Quick frustum cull: skip screens completely behind the player
        float screenCenterRel = (midZ - camZ) * facingDir;
        if (screenCenterRel < -38.0f || screenCenterRel > 100.0f) continue;

        if (showSurface) {
            // Ground voxel strip
            const VboMesh& gMesh = m_models.ground[sc.groundCutout][sc.hasLogExitPit ? 1 : 0];
            if (gMesh.valid()) {
                C3D_Mtx mv;
                Mtx_Copy(&mv, &view);
                Mtx_Translate(&mv, 0.0f, 0.0f, sc.startZ, true);
                drawMesh(gMesh, mv, 1.0f, 1.0f, 1.0f, 1.0f);
            }

            // Side forest floor borders (top slightly below y=0.0 to prevent Z-fighting; extends below PIT_FLOOR_Y)
            drawMesh(m_models.unitBox, makeBoxMV(view, -12.501f, -0.705f, midZ, 16.0f, 1.4f, SCREEN_LENGTH),
                     0.133f, 0.306f, 0.094f, 1.0f);
            drawMesh(m_models.unitBox, makeBoxMV(view,  12.501f, -0.705f, midZ, 16.0f, 1.4f, SCREEN_LENGTH),
                     0.133f, 0.306f, 0.094f, 1.0f);

            // Trees (cull beyond 74m ahead for stereo headroom)
            for (int t = 0; t < sc.treeCount; t++) {
                float tz = sc.trees[t].z;
                float rel = (tz - camZ) * facingDir;
                if (rel < -6.0f || rel > 74.0f) continue;
                C3D_Mtx mv;
                Mtx_Copy(&mv, &view);
                Mtx_Translate(&mv, sc.trees[t].x, 0.0f, tz, true);
                Mtx_RotateY(&mv, sc.trees[t].rotY, true);
                drawMesh(m_models.tree, mv, 1.0f, 1.0f, 1.0f, 1.0f);
            }

            // Boundary flags at screen start
            for (int side = -1; side <= 1; side += 2) {
                float fx = side * 5.0f;
                float fz = sc.startZ - 1.0f;
                drawMesh(m_models.unitBox, makeBoxMV(view, fx, 1.3f, fz, 0.14f, 2.6f, 0.14f),
                         0.94f, 0.88f, 0.75f, 1.0f);
                drawMesh(m_models.unitBox, makeBoxMV(view, fx + (side > 0 ? -0.55f : 0.55f), 2.25f, fz, 0.95f, 0.55f, 0.08f),
                         1.0f, 0.19f, 0.13f, 1.0f);
            }
        }

        if (showTunnel) {
            // Cave ceiling slabs
            for (int c = 0; c < sc.ceilSegCount; c++) {
                float cLen = sc.ceilMaxZ[c] - sc.ceilMinZ[c];
                float cMid = 0.5f * (sc.ceilMinZ[c] + sc.ceilMaxZ[c]);
                drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, CEIL_TOP_Y - 0.25f, cMid, PATH_WIDTH + 1.0f, 0.5f, cLen),
                         0.18f, 0.14f, 0.09f, 1.0f);
            }

            // Underground tunnel floor & walls
            drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, TUNNEL_FLOOR_Y - 0.25f, midZ, PATH_WIDTH + 1.0f, 0.5f, SCREEN_LENGTH),
                     0.35f, 0.25f, 0.16f, 1.0f);
            drawMesh(m_models.unitBox, makeBoxMV(view, -4.75f, TUNNEL_FLOOR_Y + 3.0f, midZ, 0.5f, 7.5f, SCREEN_LENGTH),
                     0.29f, 0.22f, 0.15f, 1.0f);
            drawMesh(m_models.unitBox, makeBoxMV(view,  4.75f, TUNNEL_FLOOR_Y + 3.0f, midZ, 0.5f, 7.5f, SCREEN_LENGTH),
                     0.29f, 0.22f, 0.15f, 1.0f);

            // Tunnel wall torches
            for (int s = -1; s <= 1; s += 2) {
                float tx = s * 4.3f;
                float tz = sc.startZ - 2.0f;
                float ty = TUNNEL_FLOOR_Y + 2.5f;
                float flicker = 0.9f + 0.18f * sinf(world.torchTime * 14.0f + sc.torchSeed[s > 0 ? 1 : 0]);
                drawMesh(m_models.unitBox, makeBoxMV(view, tx, ty, tz, 0.5f, 0.16f, 0.16f),
                         0.16f, 0.12f, 0.09f, 1.0f);
                drawMesh(m_models.unitBox, makeBoxMV(view, tx, ty + 0.4f, tz, 0.12f, 0.9f, 0.12f, 0.0f, 0.0f, s > 0 ? -0.15f : 0.15f),
                         0.42f, 0.29f, 0.16f, 1.0f);
                drawMesh(m_models.unitCone, makeBoxMV(view, tx, ty + 1.05f, tz, 0.4f, 0.55f * flicker, 0.4f),
                         1.0f, 0.44f, 0.09f, 1.0f, true);
                drawMesh(m_models.unitCone, makeBoxMV(view, tx, ty + 1.00f, tz, 0.2f, 0.30f * flicker, 0.2f),
                         1.0f, 0.82f, 0.25f, 1.0f, true);
            }
        }
    }
}

void Renderer3D::renderDynamicEntities(const World& world, const Player& player,
                                       const C3D_Mtx& view, float camZ) {
    bool showSurface = (!player.inTunnel || player.climbing != 0 || player.y > -4.0f);
    bool showTunnel  = (player.inTunnel || player.climbing != 0 || player.y < -1.0f);

    // 1. Static hazards (stationary logs, pits, shafts, spikes, scorpions)
    for (const auto& h : world.hazards) {
        if (!h.active) continue;
        float hz = (h.type == HAZ_LADDER_SHAFT || h.type == HAZ_TARPIT || h.type == HAZ_WATER || h.type == HAZ_LOG_EXIT_PIT)
                 ? h.centerZ : h.z;
        if (fabsf(hz - camZ) > 90.0f) continue;

        if (h.type == HAZ_LOG && showSurface) {
            C3D_Mtx mv;
            Mtx_Copy(&mv, &view);
            Mtx_Translate(&mv, 0.0f, 0.45f, h.z, true);
            drawMesh(m_models.log, mv, 1.0f, 1.0f, 1.0f, 1.0f);
        } else if (h.type == HAZ_TARPIT && showSurface) {
            float pitLen = maxf(h.maxZ - h.minZ, 21.2f);
            drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, -0.6f, h.centerZ, 5.2f, 0.2f, pitLen),
                     0.02f, 0.02f, 0.02f, 1.0f, true);
            drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, PIT_FLOOR_Y - 0.1f, h.centerZ, 5.2f, 0.2f, pitLen),
                     0.0f, 0.0f, 0.0f, 1.0f, true);
        } else if (h.type == HAZ_WATER && showSurface) {
            float pitLen = maxf(h.maxZ - h.minZ, 21.2f);
            drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, PIT_FLOOR_Y - 0.1f, h.centerZ, 5.2f, 0.2f, pitLen),
                     0.0f, 0.0f, 0.0f, 1.0f, true);
            drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, -0.6f, h.centerZ, 5.2f, 0.3f, pitLen),
                     0.10f, 0.42f, 0.67f, 0.85f, false);
        } else if (h.type == HAZ_LOG_EXIT_PIT && showSurface) {
            drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, -1.05f, h.centerZ, PATH_WIDTH + 1.0f, 0.2f, 1.6f),
                     0.02f, 0.02f, 0.02f, 1.0f, true);
            for (int x = -4; x <= 4; x++) {
                drawMesh(m_models.unitCone, makeBoxMV(view, (float)x, -0.55f, h.centerZ, 0.56f, 0.90f, 0.56f),
                         0.55f, 0.57f, 0.60f, 1.0f, false);
            }
        } else if (h.type == HAZ_LADDER_SHAFT) {
            // Lower shaft walls sit strictly from y=-7.05 up to y=-1.35 (flush below ground dirt skirt, zero Z-fighting)
            drawMesh(m_models.unitBox, makeBoxMV(view, -2.65f, -4.20f, h.centerZ, 0.30f, 5.70f, 3.60f),
                     0.18f, 0.14f, 0.09f, 1.0f);
            drawMesh(m_models.unitBox, makeBoxMV(view,  2.65f, -4.20f, h.centerZ, 0.30f, 5.70f, 3.60f),
                     0.18f, 0.14f, 0.09f, 1.0f);
            drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, -4.20f, h.centerZ - 1.65f, 5.60f, 5.70f, 0.30f),
                     0.18f, 0.14f, 0.09f, 1.0f);
            drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, -4.20f, h.centerZ + 1.65f, 5.60f, 5.70f, 0.30f),
                     0.18f, 0.14f, 0.09f, 1.0f);
            if (h.plugVisible) {
                drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, CEIL_TOP_Y - 0.25f, h.centerZ, PATH_WIDTH + 1.0f, 0.5f, h.half * 2.0f + 0.1f),
                         0.18f, 0.14f, 0.09f, 1.0f);
            }
            if (h.ladderVisible) {
                drawMesh(m_models.unitBox, makeBoxMV(view, -0.5f, -5.0f, h.ladderZ, 0.12f, 9.5f, 0.12f),
                         0.78f, 0.60f, 0.31f, 1.0f);
                drawMesh(m_models.unitBox, makeBoxMV(view,  0.5f, -5.0f, h.ladderZ, 0.12f, 9.5f, 0.12f),
                         0.78f, 0.60f, 0.31f, 1.0f);
                for (float ry = -0.5f; ry >= TUNNEL_FLOOR_Y + 2.2f; ry -= 0.8f) {
                    drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, ry, h.ladderZ, 1.0f, 0.09f, 0.09f),
                             0.78f, 0.60f, 0.31f, 1.0f);
                }
            }
        } else if (h.type == HAZ_SCORPION && showTunnel) {
            C3D_Mtx mv;
            Mtx_Copy(&mv, &view);
            Mtx_Translate(&mv, 0.0f, h.curY, h.z, true);
            Mtx_RotateY(&mv, h.rotY, true);
            Mtx_RotateZ(&mv, h.rotZ, true);
            drawMesh(m_models.scorpion, mv, 1.0f, 1.0f, 1.0f, 1.0f);
            // Cyan eyes & glowing stinger
            drawMesh(m_models.unitBox, makeBoxMV(mv, -0.22f, 0.51f, 0.70f, 0.18f, 0.18f, 0.18f), 0.0f, 1.0f, 1.0f, 1.0f, true);
            drawMesh(m_models.unitBox, makeBoxMV(mv,  0.22f, 0.51f, 0.70f, 0.18f, 0.18f, 0.18f), 0.0f, 1.0f, 1.0f, 1.0f, true);
            drawMesh(m_models.unitBox, makeBoxMV(mv,  0.0f,  1.21f,-0.66f, 0.35f, 0.31f, 0.35f), 1.0f, 0.92f, 0.0f, 1.0f, true);
        }
    }

    if (showSurface) {
    // 2. Rolling logs + textured landing warning stripes
    for (const auto& l : world.rollingLogs) {
        if (!l.active) continue;
        if (fabsf(l.z - camZ) > 95.0f) continue;
        if (l.visible) {
            C3D_Mtx mv;
            Mtx_Copy(&mv, &view);
            Mtx_Translate(&mv, 0.0f, l.y, l.z, true);
            Mtx_RotateX(&mv, l.rotX, true);
            drawMesh(m_models.log, mv, 1.0f, 1.0f, 1.0f, 1.0f);
        }
        if (l.showShadow) {
            C3D_Mtx mv = makeBoxMV(view, 0.0f, 0.03f, l.z, l.bandWidth, 1.0f, 1.8f);
            drawTexturedPlane(mv, l.bandOpacity);
        }
    }

    // 3. Opening quicksand pits
    for (const auto& pit : world.openingPits) {
        if (!pit.active || fabsf(pit.z - camZ) > 95.0f) continue;
        drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, PIT_FLOOR_Y - 0.1f, pit.z, 5.2f, 0.2f, 21.2f),
                 0.0f, 0.0f, 0.0f, 1.0f, true);
        C3D_Mtx baseMv;
        Mtx_Copy(&baseMv, &view);
        Mtx_Translate(&baseMv, 0.0f, 0.0f, pit.z, true);

        for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) {
            const auto& seg = pit.segs[s];
            if (!seg.visible) continue;
            C3D_Mtx mL;
            Mtx_Copy(&mL, &baseMv);
            Mtx_Translate(&mL, seg.leftX, seg.sinkY, 0.0f, true);
            drawMesh(m_models.qsSegL[s], mL, 1.0f, 1.0f, 1.0f, 1.0f);
            C3D_Mtx mR;
            Mtx_Copy(&mR, &baseMv);
            Mtx_Translate(&mR, seg.rightX, seg.sinkY, 0.0f, true);
            drawMesh(m_models.qsSegR[s], mR, 1.0f, 1.0f, 1.0f, 1.0f);
        }
    }

    // 4. Vines
    for (const auto& v : world.vines) {
        if (!v.active || fabsf(v.centerZ - camZ) > 95.0f) continue;
        C3D_Mtx mv;
        Mtx_Copy(&mv, &view);
        Mtx_Translate(&mv, 0.0f, v.pivotY, v.centerZ, true);
        Mtx_RotateX(&mv, v.angle, true);
        drawMesh(m_models.vine, mv, 1.0f, 1.0f, 1.0f, 1.0f);
    }

    // 5. Crocodiles
    for (const auto& c : world.crocs) {
        if (!c.active || fabsf(c.z - camZ) > 95.0f) continue;
        C3D_Mtx baseMv;
        Mtx_Copy(&baseMv, &view);
        Mtx_Translate(&baseMv, 0.0f, -0.31f, c.z, true);
        drawMesh(m_models.crocBase, baseMv, 1.0f, 1.0f, 1.0f, 1.0f);

        ColorRGBA ec = hexToRGBA(c.eyeColor, 1.0f);
        const float vs = 0.22f;
        drawMesh(m_models.unitBox, makeBoxMV(baseMv, -3.2f*vs, 3.2f*vs, 0.0f, 2.2f*vs, 2.0f*vs, 2.2f*vs), ec.r, ec.g, ec.b, 1.0f, true);
        drawMesh(m_models.unitBox, makeBoxMV(baseMv,  3.2f*vs, 3.2f*vs, 0.0f, 2.2f*vs, 2.0f*vs, 2.2f*vs), ec.r, ec.g, ec.b, 1.0f, true);
        drawMesh(m_models.unitBox, makeBoxMV(baseMv, -3.2f*vs, 3.2f*vs, 1.0f*vs, 0.9f*vs, 1.6f*vs, 0.5f*vs), 0.0f, 0.0f, 0.0f, 1.0f, true);
        drawMesh(m_models.unitBox, makeBoxMV(baseMv,  3.2f*vs, 3.2f*vs, 1.0f*vs, 0.9f*vs, 1.6f*vs, 0.5f*vs), 0.0f, 0.0f, 0.0f, 1.0f, true);

        C3D_Mtx jawMv;
        Mtx_Copy(&jawMv, &baseMv);
        Mtx_Translate(&jawMv, 0.0f, 2.0f * vs, 3.0f * vs, true);
        Mtx_RotateX(&jawMv, c.currentAngle, true);
        drawMesh(m_models.crocUpperJaw, jawMv, 1.0f, 1.0f, 1.0f, 1.0f);
        // Thin red upper mouth-roof plates inside the teeth ring (visible when open, hidden when closed)
        drawMesh(m_models.unitBox, makeBoxMV(jawMv, 0.0f, -0.04f * vs, 3.0f * vs, 4.8f * vs, 0.08f * vs, 5.8f * vs),
                 0.91f, 0.09f, 0.09f, 1.0f);
        drawMesh(m_models.unitBox, makeBoxMV(jawMv, 0.0f, -0.04f * vs, 7.4f * vs, 2.8f * vs, 0.08f * vs, 3.0f * vs),
                 0.91f, 0.09f, 0.09f, 1.0f);
    }

    // 6. Campfires
    for (const auto& f : world.campfires) {
        if (!f.active || fabsf(f.z - camZ) > 95.0f) continue;
        C3D_Mtx baseMv;
        Mtx_Copy(&baseMv, &view);
        Mtx_Translate(&baseMv, 0.0f, 0.0f, f.z, true);
        drawMesh(m_models.fireBase, baseMv, 1.0f, 1.0f, 1.0f, 1.0f);

        C3D_Mtx coreMv;
        Mtx_Copy(&coreMv, &baseMv);
        Mtx_Translate(&coreMv, 0.0f, 0.22f, 0.0f, true);
        Mtx_Scale(&coreMv, f.coreScaleXZ, f.coreScaleY, f.coreScaleXZ);
        drawMesh(m_models.fireCore, coreMv, 1.0f, 1.0f, 1.0f, 1.0f, true);

        const VboMesh* fMeshes[3] = {&m_models.fireMain, &m_models.fireSide1, &m_models.fireSide2};
        const float fOff[3][3] = {{0.0f, 0.22f, 0.0f}, {-0.35f, 0.20f, 0.20f}, {0.35f, 0.20f, -0.20f}};
        for (int k = 0; k < 3; k++) {
            C3D_Mtx fm;
            Mtx_Copy(&fm, &baseMv);
            Mtx_Translate(&fm, fOff[k][0], fOff[k][1], fOff[k][2], true);
            Mtx_RotateZ(&fm, f.flameRotZ[k], true);
            Mtx_RotateX(&fm, f.flameRotX[k], true);
            Mtx_Scale(&fm, 1.0f, f.flameScaleY[k], 1.0f);
            drawMesh(*fMeshes[k], fm, 1.0f, 1.0f, 1.0f, 1.0f, true);
        }

        static const uint32_t eCols[3] = {0xffe033, 0xff6600, 0xff2200};
        for (int k = 0; k < 8; k++) {
            ColorRGBA ec = hexToRGBA(eCols[k % 3], 1.0f);
            drawMesh(m_models.unitBox,
                     makeBoxMV(baseMv, f.emberPos[k][0], f.emberPos[k][1], f.emberPos[k][2], 0.11f, 0.11f, 0.11f),
                     ec.r, ec.g, ec.b, 1.0f, true);
        }
    }

    // 7. Snakes
    for (const auto& s : world.snakes) {
        if (!s.active || fabsf(s.z - camZ) > 95.0f) continue;
        C3D_Mtx baseMv;
        Mtx_Copy(&baseMv, &view);
        Mtx_Translate(&baseMv, 0.0f, 0.0f, s.z, true);
        Mtx_RotateY(&baseMv, s.rotY, true);
        drawMesh(m_models.snakeBody, baseMv, 1.0f, 1.0f, 1.0f, 1.0f);

        C3D_Mtx tMv;
        Mtx_Copy(&tMv, &baseMv);
        Mtx_Translate(&tMv, 0.0f, 1.08f, 0.60f, true);
        Mtx_RotateX(&tMv, s.tongueRotX, true);
        drawMesh(m_models.snakeTongue, tMv, 1.0f, 1.0f, 1.0f, 1.0f, true);

        C3D_Mtx tailMv;
        Mtx_Copy(&tailMv, &baseMv);
        Mtx_Translate(&tailMv, 0.0f, 0.0f, -0.54f, true);
        Mtx_RotateY(&tailMv, s.tailRotY, true);
        drawMesh(m_models.snakeTail, tailMv, 1.0f, 1.0f, 1.0f, 1.0f);

        // Red eyes
        drawMesh(m_models.unitBox, makeBoxMV(baseMv, -0.12f, 1.32f, 0.36f, 0.10f, 0.10f, 0.10f), 1.0f, 0.06f, 0.06f, 1.0f, true);
        drawMesh(m_models.unitBox, makeBoxMV(baseMv,  0.12f, 1.32f, 0.36f, 0.10f, 0.10f, 0.10f), 1.0f, 0.06f, 0.06f, 1.0f, true);
    }

    // 8. Treasures
    for (const auto& tr : world.treasures) {
        if (!tr.active || tr.collected || fabsf(tr.z - camZ) > 95.0f) continue;
        const VboMesh* tm = &m_models.treasureGold;
        switch (tr.kind) {
            case TR_MONEY:   tm = &m_models.treasureMoney; break;
            case TR_SILVER:  tm = &m_models.treasureSilver; break;
            case TR_GOLD:    tm = &m_models.treasureGold; break;
            case TR_DIAMOND: tm = &m_models.treasureDiamond; break;
        }
        C3D_Mtx mv;
        Mtx_Copy(&mv, &view);
        Mtx_Translate(&mv, 0.0f, tr.y, tr.z, true);
        Mtx_RotateY(&mv, tr.rotY, true);
        drawMesh(*tm, mv, 1.0f, 1.0f, 1.0f, 1.0f, true);
    }

    // 9. Shattered log debris
    for (const auto& d : world.debris) {
        if (!d.active) continue;
        float sc = d.size * minf(1.0f, d.life / 0.3f);
        ColorRGBA col = hexToRGBA(d.color, 1.0f);
        drawMesh(m_models.unitBox, makeBoxMV(view, d.x, d.y, d.z, sc, sc, sc, d.rotX, d.rotY, 0.0f),
                 col.r, col.g, col.b, 1.0f);
    }
    } // end showSurface
}

void Renderer3D::renderTunnelCorridor(const World& world, const Player& player, const C3D_Mtx& view) {
    bool showTunnel = (player.inTunnel || player.climbing != 0 || player.y < -1.0f);
    if (!showTunnel) return;
    for (const auto& wl : world.tunnelWalls) {
        if (!wl.active) continue;
        C3D_Mtx baseMv;
        Mtx_Copy(&baseMv, &view);
        Mtx_Translate(&baseMv, -4.5f, TUNNEL_FLOOR_Y, wl.z - 0.5f, true);

        // Mortar backing
        drawMesh(m_models.unitBox, makeBoxMV(baseMv, 4.5f, 2.5f, 0.625f, 9.0f, 5.0f, 0.25f),
                 0.66f, 0.61f, 0.53f, 1.0f);
        // Bricks
        C3D_Mtx bMv;
        Mtx_Copy(&bMv, &baseMv);
        Mtx_Translate(&bMv, 0.0f, 0.0f, 0.125f, true);
        drawMesh(m_models.brickWallBricks, bMv, 1.0f, 1.0f, 1.0f, 1.0f);
    }
}

void Renderer3D::renderSkyCanopy(const World& world, const Player& player,
                                 const C3D_Mtx& view, float camZ, bool northFacing) {
    if (player.inTunnel || player.y < -4.0f) return;

    float facingDir = northFacing ? -1.0f : 1.0f;
    float centerZ = camZ + facingDir * 42.0f;
    // Softly part the cloud deck during respawn drop from y=12m
    float fadeAbove = clampf((11.0f - player.camY) / 2.2f, 0.25f, 1.0f);

    // Disable depth writes so translucent mist layers blend cleanly back-to-front
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);

    // Layer 4: opaque-ish cloud ceiling above vine pivots (y=9.0m) and below log spawn (y=12.0m)
    drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, 10.4f, centerZ, 46.0f, 0.20f, 110.0f),
             1.18f, 1.22f, 1.25f, 0.95f * fadeAbove, true);
    // Layer 3: dense mist bank
    drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, 9.5f, centerZ, 46.0f, 0.15f, 110.0f),
             1.14f, 1.18f, 1.22f, 0.68f * fadeAbove, true);

    // Drifting world-anchored cloud billows for parallax depth
    int baseCell = (int)floorf(camZ / 12.0f);
    for (int k = 0; k < 8; k++) {
        int cell = baseCell + (northFacing ? -k : k);
        uint32_t h = (uint32_t)cell * 2654435761u ^ 0x51A7C3D5u;
        float h0 = (h & 0xFFu) / 255.0f;
        float h1 = ((h >> 8) & 0xFFu) / 255.0f;
        float h2 = ((h >> 16) & 0xFFu) / 255.0f;
        float px = lerpf(-4.5f, 4.5f, h0) + sinf(world.torchTime * 0.22f + cell * 1.3f) * 1.2f;
        float py = lerpf(8.65f, 9.65f, h1);
        float pz = cell * 12.0f + (h2 - 0.5f) * 6.0f;
        float sx = lerpf(5.0f, 9.0f, h2);
        float sy = lerpf(0.8f, 1.3f, h0);
        float sz = lerpf(5.5f, 9.5f, h1);
        drawMesh(m_models.unitBox, makeBoxMV(view, px, py, pz, sx, sy, sz),
                 1.15f, 1.19f, 1.22f, 0.34f * fadeAbove, true);
    }

    // Layer 2: mid mist veil
    drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, 8.8f, centerZ, 46.0f, 0.12f, 110.0f),
             1.06f, 1.12f, 1.17f, 0.40f * fadeAbove, true);
    // Layer 1: lowest wispy mist veil
    drawMesh(m_models.unitBox, makeBoxMV(view, 0.0f, 8.2f, centerZ, 46.0f, 0.10f, 110.0f),
             1.00f, 1.07f, 1.12f, 0.22f * fadeAbove, true);

    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
}

void Renderer3D::renderArms(const Player& player, float fadeMult) {
    (void)fadeMult;
    C3D_Mtx ident;
    Mtx_Identity(&ident);

    // Zero-parallax monoscopic projection fixed to BASE_FOV so arms stay anchored during tunnel warp FOV
    C3D_Mtx armsProj;
    Mtx_PerspTilt(&armsProj, C3D_AngleFromDegrees(BASE_FOV), C3D_AspectRatioTop, 0.05f, 10.0f, false);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, m_uLocProjection, &armsProj);

    // Draw arms directly in camera space, strictly back-to-front (no depth clipping against near walls)
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);

    if (player.showGripBar) {
        // Vine rope anchored flush to the center of the grip bar (0, 0.144, -0.690)
        drawMesh(m_models.unitBox, makeBoxMV(ident, 0.0f, 2.081f, -1.185f, 0.08f, 4.0f, 0.08f, -0.25f, 0.0f, 0.0f),
                 0.235f, 0.431f, 0.157f, 1.0f);
        // Wooden grip bar aligned to Harry's extended fists (±0.291, +0.144, -0.690)
        drawMesh(m_models.unitBox, makeBoxMV(ident, 0.0f, 0.144f, -0.690f, 0.72f, 0.09f, 0.09f),
                 0.60f, 0.36f, 0.125f, 1.0f);
        // Vine knot wrapping the center of the bar
        drawMesh(m_models.unitBox, makeBoxMV(ident, 0.0f, 0.17f, -0.690f, 0.12f, 0.14f, 0.12f),
                 0.361f, 0.557f, 0.220f, 1.0f);
    }

    C3D_Mtx mUpL;
    Mtx_Identity(&mUpL);
    Mtx_Translate(&mUpL, player.armPosL[0], player.armPosL[1], player.armPosL[2], true);
    Mtx_RotateY(&mUpL, -player.armYawL, true);
    Mtx_RotateZ(&mUpL, -player.armRollL, true);
    Mtx_RotateX(&mUpL, player.armRotXL, true);

    C3D_Mtx mUpR;
    Mtx_Identity(&mUpR);
    Mtx_Translate(&mUpR, player.armPosR[0], player.armPosR[1], player.armPosR[2], true);
    Mtx_RotateY(&mUpR, player.armYawR, true);
    Mtx_RotateZ(&mUpR, player.armRollR, true);
    Mtx_RotateX(&mUpR, player.armRotXR, true);

    C3D_Mtx mForeL;
    Mtx_Copy(&mForeL, &mUpL);
    Mtx_Translate(&mForeL, 0.0f, -ModelLibrary::ARM_UPPER_LEN, 0.0f, true);
    Mtx_RotateX(&mForeL, player.armElbowL, true);

    C3D_Mtx mForeR;
    Mtx_Copy(&mForeR, &mUpR);
    Mtx_Translate(&mForeR, 0.0f, -ModelLibrary::ARM_UPPER_LEN, 0.0f, true);
    Mtx_RotateX(&mForeR, player.armElbowR, true);

    drawMesh(m_models.armForearmL, mForeL, 1.0f, 1.0f, 1.0f, 1.0f);
    drawMesh(m_models.armForearmR, mForeR, 1.0f, 1.0f, 1.0f, 1.0f);
    drawMesh(m_models.armUpper, mUpL, 1.0f, 1.0f, 1.0f, 1.0f);
    drawMesh(m_models.armUpper, mUpR, 1.0f, 1.0f, 1.0f, 1.0f);

    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
}
