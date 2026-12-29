#include "scene_renderer.hpp"
#include "world.hpp"
#include "player.hpp"
#include <cmath>

namespace {

static void renderScreens(GfxBackend& gfx, const World& world, const Player& player,
                          const GfxMtx& view, float camZ, bool northFacing) {
    const ModelLibrary& models = gfx.models();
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
            const VboMesh& gMesh = models.ground[sc.groundCutout][sc.hasLogExitPit ? 1 : 0];
            if (gMesh.valid()) {
                GfxMtx mv;
                gfxMtxCopy(mv, view);
                gfxMtxTranslate(mv, 0.0f, 0.0f, sc.startZ);
                gfx.drawMesh(gMesh, mv, 1.0f, 1.0f, 1.0f, 1.0f);
            }

            // Side forest floor borders (top slightly below y=0.0 to prevent Z-fighting; extends below PIT_FLOOR_Y)
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, -12.501f, -0.705f, midZ, 16.0f, 1.4f, SCREEN_LENGTH),
                         0.133f, 0.306f, 0.094f, 1.0f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view,  12.501f, -0.705f, midZ, 16.0f, 1.4f, SCREEN_LENGTH),
                         0.133f, 0.306f, 0.094f, 1.0f);

            // Trees (cull beyond 74m ahead for stereo headroom)
            for (int t = 0; t < sc.treeCount; t++) {
                float tz = sc.trees[t].z;
                float rel = (tz - camZ) * facingDir;
                if (rel < -6.0f || rel > 74.0f) continue;
                GfxMtx mv;
                gfxMtxCopy(mv, view);
                gfxMtxTranslate(mv, sc.trees[t].x, 0.0f, tz);
                gfxMtxRotateY(mv, sc.trees[t].rotY);
                gfx.drawMesh(models.tree, mv, 1.0f, 1.0f, 1.0f, 1.0f);
            }

            // Boundary flags at screen start
            for (int side = -1; side <= 1; side += 2) {
                float fx = side * 5.0f;
                float fz = sc.startZ - 1.0f;
                gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, fx, 1.3f, fz, 0.14f, 2.6f, 0.14f),
                             0.94f, 0.88f, 0.75f, 1.0f);
                gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, fx + (side > 0 ? -0.55f : 0.55f), 2.25f, fz, 0.95f, 0.55f, 0.08f),
                             1.0f, 0.19f, 0.13f, 1.0f);
            }
        }

        if (showTunnel) {
            // Cave ceiling slabs
            for (int c = 0; c < sc.ceilSegCount; c++) {
                float cLen = sc.ceilMaxZ[c] - sc.ceilMinZ[c];
                float cMid = 0.5f * (sc.ceilMinZ[c] + sc.ceilMaxZ[c]);
                gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, CEIL_TOP_Y - 0.25f, cMid, PATH_WIDTH + 1.0f, 0.5f, cLen),
                             0.18f, 0.14f, 0.09f, 1.0f);
            }

            // Underground tunnel floor & walls
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, TUNNEL_FLOOR_Y - 0.25f, midZ, PATH_WIDTH + 1.0f, 0.5f, SCREEN_LENGTH),
                         0.35f, 0.25f, 0.16f, 1.0f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, -4.75f, TUNNEL_FLOOR_Y + 3.0f, midZ, 0.5f, 7.5f, SCREEN_LENGTH),
                         0.29f, 0.22f, 0.15f, 1.0f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view,  4.75f, TUNNEL_FLOOR_Y + 3.0f, midZ, 0.5f, 7.5f, SCREEN_LENGTH),
                         0.29f, 0.22f, 0.15f, 1.0f);

            // Tunnel wall torches
            for (int s = -1; s <= 1; s += 2) {
                float tx = s * 4.3f;
                float tz = sc.startZ - 2.0f;
                float ty = TUNNEL_FLOOR_Y + 2.5f;
                float flicker = 0.9f + 0.18f * sinf(world.torchTime * 14.0f + sc.torchSeed[s > 0 ? 1 : 0]);
                gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, tx, ty, tz, 0.5f, 0.16f, 0.16f),
                             0.16f, 0.12f, 0.09f, 1.0f);
                gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, tx, ty + 0.4f, tz, 0.12f, 0.9f, 0.12f, 0.0f, 0.0f, s > 0 ? -0.15f : 0.15f),
                             0.42f, 0.29f, 0.16f, 1.0f);
                gfx.drawMesh(models.unitCone, gfxMakeBoxMV(view, tx, ty + 1.05f, tz, 0.4f, 0.55f * flicker, 0.4f),
                             1.0f, 0.44f, 0.09f, 1.0f, true);
                gfx.drawMesh(models.unitCone, gfxMakeBoxMV(view, tx, ty + 1.00f, tz, 0.2f, 0.30f * flicker, 0.2f),
                             1.0f, 0.82f, 0.25f, 1.0f, true);
            }
        }
    }
}

static void renderDynamicEntities(GfxBackend& gfx, const World& world, const Player& player,
                                  const GfxMtx& view, float camZ) {
    const ModelLibrary& models = gfx.models();
    bool showSurface = (!player.inTunnel || player.climbing != 0 || player.y > -4.0f);
    bool showTunnel  = (player.inTunnel || player.climbing != 0 || player.y < -1.0f);

    // 1. Static hazards (stationary logs, pits, shafts, spikes, scorpions)
    for (const auto& h : world.hazards) {
        if (!h.active) continue;
        float hz = (h.type == HAZ_LADDER_SHAFT || h.type == HAZ_TARPIT || h.type == HAZ_WATER || h.type == HAZ_LOG_EXIT_PIT)
                 ? h.centerZ : h.z;
        if (fabsf(hz - camZ) > 90.0f) continue;

        if (h.type == HAZ_LOG && showSurface) {
            GfxMtx mv;
            gfxMtxCopy(mv, view);
            gfxMtxTranslate(mv, 0.0f, 0.45f, h.z);
            gfx.drawMesh(models.log, mv, 1.0f, 1.0f, 1.0f, 1.0f);
        } else if (h.type == HAZ_TARPIT && showSurface) {
            float pitLen = maxf(h.maxZ - h.minZ, 21.2f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, -0.6f, h.centerZ, 5.2f, 0.2f, pitLen),
                         0.02f, 0.02f, 0.02f, 1.0f, true);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, PIT_FLOOR_Y - 0.1f, h.centerZ, 5.2f, 0.2f, pitLen),
                         0.0f, 0.0f, 0.0f, 1.0f, true);
        } else if (h.type == HAZ_WATER && showSurface) {
            float pitLen = maxf(h.maxZ - h.minZ, 21.2f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, PIT_FLOOR_Y - 0.1f, h.centerZ, 5.2f, 0.2f, pitLen),
                         0.0f, 0.0f, 0.0f, 1.0f, true);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, -0.6f, h.centerZ, 5.2f, 0.3f, pitLen),
                         0.10f, 0.42f, 0.67f, 0.85f, false);
        } else if (h.type == HAZ_LOG_EXIT_PIT && showSurface) {
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, -1.05f, h.centerZ, PATH_WIDTH + 1.0f, 0.2f, 1.6f),
                         0.02f, 0.02f, 0.02f, 1.0f, true);
            for (int x = -4; x <= 4; x++) {
                gfx.drawMesh(models.unitCone, gfxMakeBoxMV(view, (float)x, -0.55f, h.centerZ, 0.56f, 0.90f, 0.56f),
                             0.55f, 0.57f, 0.60f, 1.0f, false);
            }
        } else if (h.type == HAZ_LADDER_SHAFT) {
            // Lower shaft walls sit strictly from y=-7.05 up to y=-1.35 (flush below ground dirt skirt, zero Z-fighting)
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, -2.65f, -4.20f, h.centerZ, 0.30f, 5.70f, 3.60f),
                         0.18f, 0.14f, 0.09f, 1.0f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view,  2.65f, -4.20f, h.centerZ, 0.30f, 5.70f, 3.60f),
                         0.18f, 0.14f, 0.09f, 1.0f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, -4.20f, h.centerZ - 1.65f, 5.60f, 5.70f, 0.30f),
                         0.18f, 0.14f, 0.09f, 1.0f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, -4.20f, h.centerZ + 1.65f, 5.60f, 5.70f, 0.30f),
                         0.18f, 0.14f, 0.09f, 1.0f);
            if (h.plugVisible) {
                gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, CEIL_TOP_Y - 0.25f, h.centerZ, PATH_WIDTH + 1.0f, 0.5f, h.half * 2.0f + 0.1f),
                             0.18f, 0.14f, 0.09f, 1.0f);
            }
            if (h.ladderVisible) {
                gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, -0.5f, -5.0f, h.ladderZ, 0.12f, 9.5f, 0.12f),
                             0.78f, 0.60f, 0.31f, 1.0f);
                gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view,  0.5f, -5.0f, h.ladderZ, 0.12f, 9.5f, 0.12f),
                             0.78f, 0.60f, 0.31f, 1.0f);
                for (float ry = -0.5f; ry >= TUNNEL_FLOOR_Y + 2.2f; ry -= 0.8f) {
                    gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, ry, h.ladderZ, 1.0f, 0.09f, 0.09f),
                                 0.78f, 0.60f, 0.31f, 1.0f);
                }
            }
        } else if (h.type == HAZ_SCORPION && showTunnel) {
            GfxMtx mv;
            gfxMtxCopy(mv, view);
            gfxMtxTranslate(mv, 0.0f, h.curY, h.z);
            gfxMtxRotateY(mv, h.rotY);
            gfxMtxRotateZ(mv, h.rotZ);
            gfx.drawMesh(models.scorpion, mv, 1.0f, 1.0f, 1.0f, 1.0f);
            // Cyan eyes & glowing stinger
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(mv, -0.22f, 0.51f, 0.70f, 0.18f, 0.18f, 0.18f), 0.0f, 1.0f, 1.0f, 1.0f, true);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(mv,  0.22f, 0.51f, 0.70f, 0.18f, 0.18f, 0.18f), 0.0f, 1.0f, 1.0f, 1.0f, true);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(mv,  0.0f,  1.21f,-0.66f, 0.35f, 0.31f, 0.35f), 1.0f, 0.92f, 0.0f, 1.0f, true);
        }
    }

    if (showSurface) {
        // 2. Rolling logs + textured landing warning stripes
        for (const auto& l : world.rollingLogs) {
            if (!l.active) continue;
            if (fabsf(l.z - camZ) > 95.0f) continue;
            if (l.visible) {
                GfxMtx mv;
                gfxMtxCopy(mv, view);
                gfxMtxTranslate(mv, 0.0f, l.y, l.z);
                gfxMtxRotateX(mv, l.rotX);
                gfx.drawMesh(models.log, mv, 1.0f, 1.0f, 1.0f, 1.0f);
            }
            if (l.showShadow) {
                GfxMtx mv = gfxMakeBoxMV(view, 0.0f, 0.03f, l.z, l.bandWidth, 1.0f, 1.8f);
                gfx.drawTexturedPlane(mv, l.bandOpacity);
            }
        }

        // 3. Opening quicksand pits
        for (const auto& pit : world.openingPits) {
            if (!pit.active || fabsf(pit.z - camZ) > 95.0f) continue;
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, PIT_FLOOR_Y - 0.1f, pit.z, 5.2f, 0.2f, 21.2f),
                         0.0f, 0.0f, 0.0f, 1.0f, true);
            GfxMtx baseMv;
            gfxMtxCopy(baseMv, view);
            gfxMtxTranslate(baseMv, 0.0f, 0.0f, pit.z);

            for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) {
                const auto& seg = pit.segs[s];
                if (!seg.visible) continue;
                GfxMtx mL;
                gfxMtxCopy(mL, baseMv);
                gfxMtxTranslate(mL, seg.leftX, seg.sinkY, 0.0f);
                gfx.drawMesh(models.qsSegL[s], mL, 1.0f, 1.0f, 1.0f, 1.0f);
                GfxMtx mR;
                gfxMtxCopy(mR, baseMv);
                gfxMtxTranslate(mR, seg.rightX, seg.sinkY, 0.0f);
                gfx.drawMesh(models.qsSegR[s], mR, 1.0f, 1.0f, 1.0f, 1.0f);
            }
        }

        // 4. Vines
        for (const auto& v : world.vines) {
            if (!v.active || fabsf(v.centerZ - camZ) > 95.0f) continue;
            GfxMtx mv;
            gfxMtxCopy(mv, view);
            gfxMtxTranslate(mv, 0.0f, v.pivotY, v.centerZ);
            gfxMtxRotateX(mv, v.angle);
            gfx.drawMesh(models.vine, mv, 1.0f, 1.0f, 1.0f, 1.0f);
        }

        // 5. Crocodiles
        for (const auto& c : world.crocs) {
            if (!c.active || fabsf(c.z - camZ) > 95.0f) continue;
            GfxMtx baseMv;
            gfxMtxCopy(baseMv, view);
            gfxMtxTranslate(baseMv, 0.0f, -0.31f, c.z);
            gfx.drawMesh(models.crocBase, baseMv, 1.0f, 1.0f, 1.0f, 1.0f);

            ColorRGBA ec = hexToRGBA(c.eyeColor, 1.0f);
            const float vs = 0.22f;
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(baseMv, -3.2f*vs, 3.2f*vs, 0.0f, 2.2f*vs, 2.0f*vs, 2.2f*vs), ec.r, ec.g, ec.b, 1.0f, true);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(baseMv,  3.2f*vs, 3.2f*vs, 0.0f, 2.2f*vs, 2.0f*vs, 2.2f*vs), ec.r, ec.g, ec.b, 1.0f, true);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(baseMv, -3.2f*vs, 3.2f*vs, 1.0f*vs, 0.9f*vs, 1.6f*vs, 0.5f*vs), 0.0f, 0.0f, 0.0f, 1.0f, true);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(baseMv,  3.2f*vs, 3.2f*vs, 1.0f*vs, 0.9f*vs, 1.6f*vs, 0.5f*vs), 0.0f, 0.0f, 0.0f, 1.0f, true);

            GfxMtx jawMv;
            gfxMtxCopy(jawMv, baseMv);
            gfxMtxTranslate(jawMv, 0.0f, 2.0f * vs, 3.0f * vs);
            gfxMtxRotateX(jawMv, c.currentAngle);
            gfx.drawMesh(models.crocUpperJaw, jawMv, 1.0f, 1.0f, 1.0f, 1.0f);
            // Thin red upper mouth-roof plates inside the teeth ring (visible when open, hidden when closed)
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(jawMv, 0.0f, -0.04f * vs, 3.0f * vs, 4.8f * vs, 0.08f * vs, 5.8f * vs),
                         0.91f, 0.09f, 0.09f, 1.0f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(jawMv, 0.0f, -0.04f * vs, 7.4f * vs, 2.8f * vs, 0.08f * vs, 3.0f * vs),
                         0.91f, 0.09f, 0.09f, 1.0f);
        }

        // 6. Campfires
        for (const auto& f : world.campfires) {
            if (!f.active || fabsf(f.z - camZ) > 95.0f) continue;
            GfxMtx baseMv;
            gfxMtxCopy(baseMv, view);
            gfxMtxTranslate(baseMv, 0.0f, 0.0f, f.z);
            gfx.drawMesh(models.fireBase, baseMv, 1.0f, 1.0f, 1.0f, 1.0f);

            GfxMtx coreMv;
            gfxMtxCopy(coreMv, baseMv);
            gfxMtxTranslate(coreMv, 0.0f, 0.22f, 0.0f);
            gfxMtxScale(coreMv, f.coreScaleXZ, f.coreScaleY, f.coreScaleXZ);
            gfx.drawMesh(models.fireCore, coreMv, 1.0f, 1.0f, 1.0f, 1.0f, true);

            const VboMesh* fMeshes[3] = {&models.fireMain, &models.fireSide1, &models.fireSide2};
            const float fOff[3][3] = {{0.0f, 0.22f, 0.0f}, {-0.35f, 0.20f, 0.20f}, {0.35f, 0.20f, -0.20f}};
            for (int k = 0; k < 3; k++) {
                GfxMtx fm;
                gfxMtxCopy(fm, baseMv);
                gfxMtxTranslate(fm, fOff[k][0], fOff[k][1], fOff[k][2]);
                gfxMtxRotateZ(fm, f.flameRotZ[k]);
                gfxMtxRotateX(fm, f.flameRotX[k]);
                gfxMtxScale(fm, 1.0f, f.flameScaleY[k], 1.0f);
                gfx.drawMesh(*fMeshes[k], fm, 1.0f, 1.0f, 1.0f, 1.0f, true);
            }

            static const uint32_t eCols[3] = {0xffe033, 0xff6600, 0xff2200};
            for (int k = 0; k < 8; k++) {
                ColorRGBA ec = hexToRGBA(eCols[k % 3], 1.0f);
                gfx.drawMesh(models.unitBox,
                             gfxMakeBoxMV(baseMv, f.emberPos[k][0], f.emberPos[k][1], f.emberPos[k][2], 0.11f, 0.11f, 0.11f),
                             ec.r, ec.g, ec.b, 1.0f, true);
            }
        }

        // 7. Snakes
        for (const auto& s : world.snakes) {
            if (!s.active || fabsf(s.z - camZ) > 95.0f) continue;
            GfxMtx baseMv;
            gfxMtxCopy(baseMv, view);
            gfxMtxTranslate(baseMv, 0.0f, 0.0f, s.z);
            gfxMtxRotateY(baseMv, s.rotY);
            gfx.drawMesh(models.snakeBody, baseMv, 1.0f, 1.0f, 1.0f, 1.0f);

            GfxMtx tMv;
            gfxMtxCopy(tMv, baseMv);
            gfxMtxTranslate(tMv, 0.0f, 1.08f, 0.60f);
            gfxMtxRotateX(tMv, s.tongueRotX);
            gfx.drawMesh(models.snakeTongue, tMv, 1.0f, 1.0f, 1.0f, 1.0f, true);

            GfxMtx tailMv;
            gfxMtxCopy(tailMv, baseMv);
            gfxMtxTranslate(tailMv, 0.0f, 0.0f, -0.54f);
            gfxMtxRotateY(tailMv, s.tailRotY);
            gfx.drawMesh(models.snakeTail, tailMv, 1.0f, 1.0f, 1.0f, 1.0f);

            // Red eyes
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(baseMv, -0.12f, 1.32f, 0.36f, 0.10f, 0.10f, 0.10f), 1.0f, 0.06f, 0.06f, 1.0f, true);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(baseMv,  0.12f, 1.32f, 0.36f, 0.10f, 0.10f, 0.10f), 1.0f, 0.06f, 0.06f, 1.0f, true);
        }

        // 8. Treasures
        for (const auto& tr : world.treasures) {
            if (!tr.active || tr.collected || fabsf(tr.z - camZ) > 95.0f) continue;
            const VboMesh* tm = &models.treasureGold;
            switch (tr.kind) {
                case TR_MONEY:   tm = &models.treasureMoney; break;
                case TR_SILVER:  tm = &models.treasureSilver; break;
                case TR_GOLD:    tm = &models.treasureGold; break;
                case TR_DIAMOND: tm = &models.treasureDiamond; break;
            }
            GfxMtx mv;
            gfxMtxCopy(mv, view);
            gfxMtxTranslate(mv, 0.0f, tr.y, tr.z);
            gfxMtxRotateY(mv, tr.rotY);
            gfx.drawMesh(*tm, mv, 1.0f, 1.0f, 1.0f, 1.0f, true);
        }

        // 9. Shattered log debris
        for (const auto& d : world.debris) {
            if (!d.active) continue;
            float sc = d.size * minf(1.0f, d.life / 0.3f);
            ColorRGBA col = hexToRGBA(d.color, 1.0f);
            gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, d.x, d.y, d.z, sc, sc, sc, d.rotX, d.rotY, 0.0f),
                         col.r, col.g, col.b, 1.0f);
        }
    }
}

static void renderTunnelCorridor(GfxBackend& gfx, const World& world, const Player& player, const GfxMtx& view) {
    bool showTunnel = (player.inTunnel || player.climbing != 0 || player.y < -1.0f);
    if (!showTunnel) return;
    const ModelLibrary& models = gfx.models();
    for (const auto& wl : world.tunnelWalls) {
        if (!wl.active) continue;
        GfxMtx baseMv;
        gfxMtxCopy(baseMv, view);
        gfxMtxTranslate(baseMv, -4.5f, TUNNEL_FLOOR_Y, wl.z - 0.5f);

        // Mortar backing
        gfx.drawMesh(models.unitBox, gfxMakeBoxMV(baseMv, 4.5f, 2.5f, 0.625f, 9.0f, 5.0f, 0.25f),
                     0.66f, 0.61f, 0.53f, 1.0f);
        // Bricks
        GfxMtx bMv;
        gfxMtxCopy(bMv, baseMv);
        gfxMtxTranslate(bMv, 0.0f, 0.0f, 0.125f);
        gfx.drawMesh(models.brickWallBricks, bMv, 1.0f, 1.0f, 1.0f, 1.0f);
    }
}

static void renderSkyCanopy(GfxBackend& gfx, const World& world, const Player& player,
                            const GfxMtx& view, float camZ, bool northFacing) {
    if (player.inTunnel || player.y < -4.0f) return;
    const ModelLibrary& models = gfx.models();

    float facingDir = northFacing ? -1.0f : 1.0f;
    float centerZ = camZ + facingDir * 42.0f;
    // Softly part the cloud deck during respawn drop from y=12m
    float fadeAbove = clampf((11.0f - player.camY) / 2.2f, 0.25f, 1.0f);

    // Disable depth writes so translucent mist layers blend cleanly back-to-front
    gfx.setDepthTest(true, false);

    // Layer 4: dense cloud ceiling above vine pivots (y=9.0m) and below log spawn (y=12.0m)
    gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, 10.4f, centerZ, 46.0f, 0.20f, 110.0f),
                 1.18f, 1.22f, 1.25f, 0.95f * fadeAbove, true);
    // Layer 3: dense mist bank
    gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, 9.5f, centerZ, 46.0f, 0.15f, 110.0f),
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
        gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, px, py, pz, sx, sy, sz),
                     1.15f, 1.19f, 1.22f, 0.34f * fadeAbove, true);
    }

    // Layer 2: mid mist veil
    gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, 8.8f, centerZ, 46.0f, 0.12f, 110.0f),
                 1.06f, 1.12f, 1.17f, 0.40f * fadeAbove, true);
    // Layer 1: lowest wispy mist veil
    gfx.drawMesh(models.unitBox, gfxMakeBoxMV(view, 0.0f, 8.2f, centerZ, 46.0f, 0.10f, 110.0f),
                 1.00f, 1.07f, 1.12f, 0.22f * fadeAbove, true);

    gfx.setDepthTest(true, true);
}

static void renderArms(GfxBackend& gfx, const Player& player, float aspect) {
    const ModelLibrary& models = gfx.models();
    GfxMtx ident;
    gfxMtxIdentity(ident);

    // Zero-parallax monoscopic projection fixed to BASE_FOV so arms stay anchored during tunnel warp FOV
    gfx.setProjection(BASE_FOV, aspect, 0.05f, 10.0f, 0.0f);

    // Draw arms directly in camera space, strictly back-to-front (no depth clipping against near walls)
    gfx.setDepthTest(false, false);

    // On narrow portrait mobile screens gently tuck arm spacing inward so fists stay framed (1.0 on 3DS)
    float armXScale = (aspect < 1.25f) ? clampf(aspect / 1.25f, 0.58f, 1.0f) : 1.0f;

    if (player.showGripBar) {
        // Vine rope anchored flush to the center of the grip bar (0, 0.144, -0.690)
        gfx.drawMesh(models.unitBox, gfxMakeBoxMV(ident, 0.0f, 2.081f, -1.185f, 0.08f, 4.0f, 0.08f, -0.25f, 0.0f, 0.0f),
                     0.235f, 0.431f, 0.157f, 1.0f);
        // Wooden grip bar aligned to Harry's extended fists
        gfx.drawMesh(models.unitBox, gfxMakeBoxMV(ident, 0.0f, 0.144f, -0.690f, 0.72f * armXScale, 0.09f, 0.09f),
                     0.60f, 0.36f, 0.125f, 1.0f);
        // Vine knot wrapping the center of the bar
        gfx.drawMesh(models.unitBox, gfxMakeBoxMV(ident, 0.0f, 0.17f, -0.690f, 0.12f, 0.14f, 0.12f),
                     0.361f, 0.557f, 0.220f, 1.0f);
    }

    GfxMtx mUpL;
    gfxMtxIdentity(mUpL);
    gfxMtxTranslate(mUpL, player.armPosL[0] * armXScale, player.armPosL[1], player.armPosL[2]);
    gfxMtxRotateY(mUpL, -player.armYawL);
    gfxMtxRotateZ(mUpL, -player.armRollL);
    gfxMtxRotateX(mUpL, player.armRotXL);

    GfxMtx mUpR;
    gfxMtxIdentity(mUpR);
    gfxMtxTranslate(mUpR, player.armPosR[0] * armXScale, player.armPosR[1], player.armPosR[2]);
    gfxMtxRotateY(mUpR, player.armYawR);
    gfxMtxRotateZ(mUpR, player.armRollR);
    gfxMtxRotateX(mUpR, player.armRotXR);

    GfxMtx mForeL;
    gfxMtxCopy(mForeL, mUpL);
    gfxMtxTranslate(mForeL, 0.0f, -ModelLibrary::ARM_UPPER_LEN, 0.0f);
    gfxMtxRotateX(mForeL, player.armElbowL);

    GfxMtx mForeR;
    gfxMtxCopy(mForeR, mUpR);
    gfxMtxTranslate(mForeR, 0.0f, -ModelLibrary::ARM_UPPER_LEN, 0.0f);
    gfxMtxRotateX(mForeR, player.armElbowR);

    gfx.drawMesh(models.armForearmL, mForeL, 1.0f, 1.0f, 1.0f, 1.0f);
    gfx.drawMesh(models.armForearmR, mForeR, 1.0f, 1.0f, 1.0f, 1.0f);
    gfx.drawMesh(models.armUpper, mUpL, 1.0f, 1.0f, 1.0f, 1.0f);
    gfx.drawMesh(models.armUpper, mUpR, 1.0f, 1.0f, 1.0f, 1.0f);

    gfx.setDepthTest(true, true);
}

} // namespace

namespace SceneRenderer {

void renderView(GfxBackend& gfx, const World& world, const Player& player,
                float eyeIod, float fadeMult, float aspect) {
    gfx.setFadeMult(fadeMult);
    gfx.setProjection(player.fov, aspect, 0.2f, 95.0f, eyeIod);

    GfxMtx view;
    gfxMtxIdentity(view);
    gfxMtxRotateZ(view, -player.camRotZ);
    gfxMtxRotateX(view, -player.camRotX);
    gfxMtxRotateY(view, -player.camRotY);
    gfxMtxTranslate(view, 0.0f, -player.camY, -player.z);

    bool underground = player.inTunnel || player.y < -6.5f;
    if (underground) {
        // Warm tunnel torch lighting
        gfx.setLighting(0.35f, 0.80f, 0.48f,
                        0.78f, 0.62f, 0.42f,
                        0.50f, 0.38f, 0.25f,
                        0.086f * fadeMult, 0.063f * fadeMult, 0.039f * fadeMult);
    } else {
        // Bright Atari jungle sunlight
        gfx.setLighting(0.38f, 0.78f, 0.50f,
                        0.58f, 0.56f, 0.48f,
                        0.58f, 0.62f, 0.56f,
                        0.56f * fadeMult, 0.72f * fadeMult, 0.78f * fadeMult);
    }

    bool northFacing = (player.targetRotY == 0.0f);
    renderScreens(gfx, world, player, view, player.z, northFacing);
    renderDynamicEntities(gfx, world, player, view, player.z);
    renderTunnelCorridor(gfx, world, player, view);
    renderSkyCanopy(gfx, world, player, view, player.z, northFacing);
    renderArms(gfx, player, aspect);
}

} // namespace SceneRenderer
