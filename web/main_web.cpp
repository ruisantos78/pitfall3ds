#include <emscripten/emscripten.h>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include "types.hpp"
#include "world.hpp"
#include "player.hpp"
#include "audio.hpp"
#include "models.hpp"
#include "gfx_backend.hpp"
#include "scene_renderer.hpp"

// Global audio system referenced by world.cpp and player.cpp
AudioSystem g_audio;

namespace {

static ModelLibrary g_models;
static GfxBackend   g_gfx;
static World        g_world;
static Player       g_player;
static Settings     g_settings;
static GameState    g_state = STATE_MENU;

static int  g_viewW = 1280;
static int  g_viewH = 720;
static bool g_ready = false;

static InputState g_input;
static bool g_pendingActionJust = false;
static bool g_pendingTurnJust   = false;

static char g_hudJson[8192];

static void jsonAppend(size_t& pos, const char* fmt, ...) {
    if (pos >= sizeof(g_hudJson) - 1) return;
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(g_hudJson + pos, sizeof(g_hudJson) - pos, fmt, args);
    va_end(args);
    if (n > 0) {
        pos += (size_t)n;
        if (pos >= sizeof(g_hudJson)) pos = sizeof(g_hudJson) - 1;
    }
}

static void buildHudJson() {
    int curScreen = (int)floorf(-g_player.z / SCREEN_LENGTH);
    int room = screenRoom(curScreen);
    float startZ = -curScreen * SCREEN_LENGTH;
    float endZ = startZ - SCREEN_LENGTH;
    bool underground = (g_player.inTunnel || g_player.climbing != 0);
    bool north = (g_player.targetRotY == 0.0f);

    float rearLog = -1.0f;
    if (g_world.nearestLogThreat.active &&
        g_world.nearestLogThreat.screenIndex == curScreen &&
        !g_player.inTunnel && g_player.climbing == 0 && g_player.attachedVineIdx < 0 &&
        g_player.targetRotY != 0.0f &&
        g_world.nearestLogThreat.logZ < g_player.z &&
        g_world.nearestLogThreat.t <= 3.6f) {
        rearLog = clampf(1.0f - (g_world.nearestLogThreat.t / 3.6f), 0.0f, 1.0f);
    }

    size_t p = 0;
    g_hudJson[0] = '\0';
    jsonAppend(p,
        "{\"state\":%d,\"score\":%d,\"highScore\":%u,\"newRecord\":%d,\"lives\":%d,"
        "\"time\":%.2f,\"room\":%d,\"north\":%d,\"treasures\":%d,"
        "\"inTunnel\":%d,\"deathReason\":%d,\"deathFade\":%.3f,"
        "\"pz\":%.3f,\"py\":%.3f,\"startZ\":%.3f,\"rearLog\":%.3f,"
        "\"pits\":[",
        (int)g_state,
        (int)(g_player.score > 0 ? g_player.score : 0),
        (unsigned)g_settings.highScore,
        g_player.newRecord ? 1 : 0,
        (int)g_player.lives,
        maxf(0.0f, g_player.timeRemaining),
        room,
        north ? 1 : 0,
        (int)g_player.treasuresCollected,
        underground ? 1 : 0,
        (int)g_player.deathReason,
        g_player.deathFadeFactor(),
        g_player.z,
        g_player.y,
        startZ,
        rearLog);

    if (!underground) {
        bool first = true;
        for (const auto& h : g_world.hazards) {
            if (!h.active || h.screenIndex != curScreen) continue;
            if (h.type == HAZ_TARPIT || h.type == HAZ_WATER || h.type == HAZ_LADDER_SHAFT) {
                jsonAppend(p, "%s{\"t\":%d,\"z0\":%.2f,\"z1\":%.2f,\"c\":%.2f,\"l\":%d}",
                    first ? "" : ",", (int)h.type, h.minZ, h.maxZ, h.centerZ, h.hasLadder ? 1 : 0);
                first = false;
            }
        }
        jsonAppend(p, "],\"qs\":[");
        first = true;
        for (const auto& pit : g_world.openingPits) {
            if (!pit.active || pit.screenIndex != curScreen) continue;
            float sum = 0.0f;
            for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) sum += pit.segs[s].openAmount;
            float frac = sum / (float)ModelLibrary::QS_SEGMENTS;
            jsonAppend(p, "%s{\"z\":%.2f,\"r\":%.2f,\"f\":%.3f}", first ? "" : ",", pit.z, pit.radius, frac);
            first = false;
        }
        jsonAppend(p, "],\"treasures\":[");
        first = true;
        for (const auto& tr : g_world.treasures) {
            if (!tr.active || tr.collected || tr.screenIndex != curScreen) continue;
            jsonAppend(p, "%s%.2f", first ? "" : ",", tr.z);
            first = false;
        }
        jsonAppend(p, "],\"vines\":[");
        first = true;
        for (const auto& v : g_world.vines) {
            if (!v.active || v.screenIndex != curScreen) continue;
            float tipY, tipZ;
            v.getTipWorld(tipY, tipZ);
            jsonAppend(p, "%s{\"cz\":%.2f,\"ty\":%.2f,\"tz\":%.2f}", first ? "" : ",", v.centerZ, tipY, tipZ);
            first = false;
        }
        jsonAppend(p, "],\"crocs\":[");
        first = true;
        for (const auto& c : g_world.crocs) {
            if (!c.active || c.screenIndex != curScreen) continue;
            jsonAppend(p, "%s{\"z\":%.2f,\"o\":%d}", first ? "" : ",", c.z, c.isOpen ? 1 : 0);
            first = false;
        }
        jsonAppend(p, "],\"logs\":[");
        first = true;
        for (const auto& h : g_world.hazards) {
            if (!h.active || h.screenIndex != curScreen) continue;
            if (h.type == HAZ_LOG) {
                jsonAppend(p, "%s{\"z\":%.2f,\"r\":0}", first ? "" : ",", h.z);
                first = false;
            } else if (h.type == HAZ_ROLLING_LOG && h.poolIdx >= 0 && g_world.rollingLogs[h.poolIdx].visible) {
                jsonAppend(p, "%s{\"z\":%.2f,\"r\":1}", first ? "" : ",", g_world.rollingLogs[h.poolIdx].z);
                first = false;
            }
        }
        jsonAppend(p, "],\"fires\":[");
        first = true;
        for (const auto& h : g_world.hazards) {
            if (!h.active || h.screenIndex != curScreen || h.type != HAZ_FIRE) continue;
            jsonAppend(p, "%s%.2f", first ? "" : ",", h.z);
            first = false;
        }
        jsonAppend(p, "],\"snakes\":[");
        first = true;
        for (const auto& h : g_world.hazards) {
            if (!h.active || h.screenIndex != curScreen || h.type != HAZ_SNAKE) continue;
            jsonAppend(p, "%s%.2f", first ? "" : ",", h.z);
            first = false;
        }
        jsonAppend(p, "],\"shafts\":[],\"walls\":[],\"scorpions\":[]}");
    } else {
        jsonAppend(p, "],\"qs\":[],\"treasures\":[],\"vines\":[],\"crocs\":[],\"logs\":[],\"fires\":[],\"snakes\":[],\"shafts\":[");
        bool first = true;
        for (const auto& h : g_world.hazards) {
            if (!h.active || h.type != HAZ_LADDER_SHAFT || h.screenIndex != curScreen) continue;
            jsonAppend(p, "%s{\"z0\":%.2f,\"z1\":%.2f,\"c\":%.2f,\"l\":%d,\"o\":%d}",
                first ? "" : ",", h.minZ, h.maxZ, h.centerZ,
                (h.hasLadder && h.ladderVisible) ? 1 : 0,
                h.plugVisible ? 0 : 1);
            first = false;
        }
        jsonAppend(p, "],\"walls\":[");
        first = true;
        for (const auto& wl : g_world.tunnelWalls) {
            if (!wl.active || wl.z < endZ - 1.5f || wl.z > startZ + 1.5f) continue;
            jsonAppend(p, "%s%.2f", first ? "" : ",", wl.z);
            first = false;
        }
        jsonAppend(p, "],\"scorpions\":[");
        first = true;
        for (const auto& h : g_world.hazards) {
            if (!h.active || h.type != HAZ_SCORPION || h.z < endZ || h.z > startZ) continue;
            jsonAppend(p, "%s{\"z\":%.2f,\"mr\":%d}", first ? "" : ",", h.z, (h.rotY >= 1.5f) ? 1 : 0);
            first = false;
        }
        jsonAppend(p, "]}");
    }
}

} // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE
int web_init(int width, int height) {
    g_viewW = width > 0 ? width : 1280;
    g_viewH = height > 0 ? height : 720;

    g_settings.lang = LANG_EN;
    g_settings.soundEnabled = true;
    g_settings.minimapEnabled = true;
    g_settings.headBobEnabled = true;

    g_audio.init();
    g_audio.setEnabled(g_settings.soundEnabled);

    if (!g_models.init()) {
        printf("[Web] ModelLibrary::init failed\n");
        return 0;
    }
    if (!g_gfx.init(g_models)) {
        printf("[Web] GfxBackend::init failed\n");
        return 0;
    }
    g_world.init(g_models);
    g_player.reset();
    g_state = STATE_MENU;
    g_ready = true;
    buildHudJson();
    return 1;
}

EMSCRIPTEN_KEEPALIVE
void web_resize(int width, int height) {
    g_viewW = width > 0 ? width : 1;
    g_viewH = height > 0 ? height : 1;
}

EMSCRIPTEN_KEEPALIVE
void web_set_input(int fwd, int bwd, int actHeld, int actJust, int turnJust, int peekHeld) {
    g_input.moveForward   = (fwd != 0);
    g_input.moveBackward  = (bwd != 0);
    g_input.actionPressed = (actHeld != 0);
    g_input.peekHeld      = (peekHeld != 0);
    if (actJust != 0)  g_pendingActionJust = true;
    if (turnJust != 0) g_pendingTurnJust = true;
}

EMSCRIPTEN_KEEPALIVE
void web_start_run() {
    g_player.reset();
    g_world.fullReset();
    g_pendingActionJust = false;
    g_pendingTurnJust = false;
    g_state = STATE_PLAYING;
    g_audio.playTarzanYell();
}

EMSCRIPTEN_KEEPALIVE
void web_set_paused(int paused) {
    if (g_state == STATE_PLAYING && paused) g_state = STATE_PAUSED;
    else if (g_state == STATE_PAUSED && !paused) g_state = STATE_PLAYING;
}

EMSCRIPTEN_KEEPALIVE
void web_return_menu() {
    g_player.reset();
    g_world.fullReset();
    g_pendingActionJust = false;
    g_pendingTurnJust = false;
    g_state = STATE_MENU;
}

EMSCRIPTEN_KEEPALIVE
void web_set_sound(int enabled) {
    g_settings.soundEnabled = (enabled != 0);
    g_audio.setEnabled(g_settings.soundEnabled);
}

EMSCRIPTEN_KEEPALIVE
void web_set_lang(int lang) {
    g_settings.lang = (lang == 0) ? LANG_PT : LANG_EN;
}

EMSCRIPTEN_KEEPALIVE
void web_set_minimap(int enabled) {
    g_settings.minimapEnabled = (enabled != 0);
}

EMSCRIPTEN_KEEPALIVE
void web_set_headbob(int enabled) {
    g_settings.headBobEnabled = (enabled != 0);
}

EMSCRIPTEN_KEEPALIVE
void web_set_high_score(uint32_t hs) {
    if (hs > g_settings.highScore) g_settings.highScore = hs;
}

EMSCRIPTEN_KEEPALIVE
void web_step_and_render(float delta) {
    if (!g_ready) return;
    if (delta < 0.0f) delta = 0.0f;
    if (delta > 0.08f) delta = 0.08f;

    g_input.actionJustPressed = g_pendingActionJust;
    g_input.turnJustPressed   = g_pendingTurnJust;
    g_pendingActionJust = false;
    g_pendingTurnJust   = false;

    if (g_state == STATE_PLAYING) {
        bool northFacing = (g_player.targetRotY == 0.0f);
        g_world.update(delta, g_player.z, g_player.inTunnel,
                       g_player.climbing != 0, northFacing, g_player.vz);
        g_player.update(delta, g_input, g_world, g_settings);

        int curScreen = (int)floorf(-g_player.z / SCREEN_LENGTH);
        g_world.updateVisibleScreens(curScreen);

        if (g_player.isGameOver) {
            g_state = STATE_GAMEOVER;
        }
    } else if (g_state == STATE_MENU) {
        g_world.update(delta * 0.7f, g_player.z, false, false, true, 0.0f);
    }

    float fadeMult = g_player.deathFadeFactor();
    bool underground = g_player.inTunnel || g_player.y < -6.5f;
    float cr = (underground ? 0x16 : 0x38) / 255.0f;
    float cg = (underground ? 0x10 : 0x88) / 255.0f;
    float cb = (underground ? 0x0A : 0xC8) / 255.0f;
    float aspect = (g_viewH > 0) ? ((float)g_viewW / (float)g_viewH) : (16.0f / 9.0f);

    g_gfx.beginFrame(g_viewW, g_viewH, cr * fadeMult, cg * fadeMult, cb * fadeMult);
    SceneRenderer::renderView(g_gfx, g_world, g_player, 0.0f, fadeMult, aspect);

    buildHudJson();
}

EMSCRIPTEN_KEEPALIVE
const char* web_get_hud_json() {
    return g_hudJson;
}

} // extern "C"
