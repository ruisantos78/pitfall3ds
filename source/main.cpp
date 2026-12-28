#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <cstdio>
#include <cmath>
#include "types.hpp"
#include "world.hpp"
#include "player.hpp"
#include "audio.hpp"
#include "renderer3d.hpp"
#include "hud2d.hpp"

// Global audio system referenced by world.cpp and player.cpp
AudioSystem g_audio;

static World      g_world;
static Player     g_player;
static Renderer3D g_renderer;
static HUD2D      g_hud;
static Settings   g_settings;

static uint32_t loadHighScore() {
    FILE* f = fopen("sdmc:/3ds/pitfall3d/highscore.bin", "rb");
    if (!f) return 0;
    uint32_t hs = 0;
    if (fread(&hs, sizeof(hs), 1, f) != 1) hs = 0;
    fclose(f);
    return hs;
}

static InputState readInputs() {
    hidScanInput();
    u32 kDown = hidKeysDown();
    u32 kHeld = hidKeysHeld();

    circlePosition circle;
    hidCircleRead(&circle);

    touchPosition touch;
    hidTouchRead(&touch);

    InputState in;
    // Circle Pad + D-Pad movement
    in.moveForward  = (kHeld & KEY_DUP)   || (circle.dy >  40);
    in.moveBackward = (kHeld & KEY_DDOWN) || (circle.dy < -40);

    // Actions
    in.actionPressed     = (kHeld & (KEY_A | KEY_B)) != 0;
    in.actionJustPressed = (kDown & (KEY_A | KEY_B)) != 0;
    in.backJustPressed   = (kDown & KEY_B) != 0;
    in.turnJustPressed   = (kDown & (KEY_X | KEY_L | KEY_DLEFT | KEY_DRIGHT)) != 0;
    in.pauseJustPressed  = (kDown & KEY_START) != 0;
    in.muteJustPressed   = (kDown & KEY_SELECT) != 0;
    in.minimapJustPressed= (kDown & KEY_Y) != 0;
    in.peekHeld          = (kHeld & KEY_R) != 0;

    // Menu navigation (edge-triggered with D-Pad or Circle Pad)
    static bool prevPadUp = false, prevPadDown = false;
    bool padUp   = (circle.dy >  80);
    bool padDown = (circle.dy < -80);
    in.navUp    = (kDown & KEY_DUP)    || (padUp && !prevPadUp);
    in.navDown  = (kDown & KEY_DDOWN)  || (padDown && !prevPadDown);
    in.navLeft  = (kDown & KEY_DLEFT)  != 0;
    in.navRight = (kDown & KEY_DRIGHT) != 0;
    prevPadUp = padUp;
    prevPadDown = padDown;

    in.touchDown     = (kHeld & KEY_TOUCH) != 0;
    in.touchJustDown = (kDown & KEY_TOUCH) != 0;
    in.touchX = touch.px;
    in.touchY = touch.py;
    return in;
}

static void startFreshRun() {
    g_player.reset();
    g_world.fullReset();
}

int main() {
    gfxInitDefault();
    gfxSet3D(true);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);

    g_settings.lang = LANG_PT;
    g_settings.soundEnabled = true;
    g_settings.minimapEnabled = true;
    g_settings.highScore = loadHighScore();

    g_audio.init();
    g_audio.setEnabled(g_settings.soundEnabled);

    if (!g_renderer.init()) {
        g_audio.shutdown();
        C2D_Fini();
        C3D_Fini();
        gfxExit();
        return 1;
    }

    if (!g_hud.init()) {
        g_renderer.shutdown();
        g_audio.shutdown();
        C2D_Fini();
        C3D_Fini();
        gfxExit();
        return 1;
    }

    // Initialize world with pre-baked model metrics (zero runtime allocations after this!)
    ModelLibrary tmpDummyMetrics;
    // Copy exact QS segment bounds matching models.cpp
    {
        const float qsVs = 0.45f;
        const int Z_MIN = -22, Z_MAX = 22;
        const int totalRows = Z_MAX - Z_MIN + 1;
        for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) {
            int zHi = Z_MAX - (s * totalRows) / ModelLibrary::QS_SEGMENTS;
            int zLo = Z_MAX - ((s + 1) * totalRows) / ModelLibrary::QS_SEGMENTS + 1;
            tmpDummyMetrics.qsSegMinOff[s] = (zLo - 0.5f) * qsVs;
            tmpDummyMetrics.qsSegMaxOff[s] = (zHi + 0.5f) * qsVs;
        }
    }
    g_world.init(tmpDummyMetrics);
    g_player.reset();

    GameState state = STATE_MENU;
    bool optionsFromPause = false;
    int menuIndex = 0;
    bool shouldExit = false;

    u64 lastTickMs = osGetTime();

    while (aptMainLoop() && !shouldExit) {
        u64 nowMs = osGetTime();
        float delta = (float)(nowMs - lastTickMs) * 0.001f;
        lastTickMs = nowMs;
        if (delta < 0.0f) delta = 0.0f;
        if (delta > 0.08f) delta = 0.08f;

        InputState in = readInputs();

        // Global shortcuts
        if (in.muteJustPressed) {
            g_settings.soundEnabled = !g_settings.soundEnabled;
            g_audio.setEnabled(g_settings.soundEnabled);
        }
        if (state == STATE_PLAYING && in.minimapJustPressed) {
            g_settings.minimapEnabled = !g_settings.minimapEnabled;
        }

        if (state == STATE_PLAYING) {
            if (in.pauseJustPressed) {
                state = STATE_PAUSED;
                menuIndex = 0;
            } else {
                bool northFacing = (g_player.targetRotY == 0.0f);
                g_world.update(delta, g_player.z, g_player.inTunnel,
                               g_player.climbing != 0, northFacing, g_player.vz);
                g_player.update(delta, in, g_world, g_settings);

                int curScreen = (int)floorf(-g_player.z / SCREEN_LENGTH);
                g_world.updateVisibleScreens(curScreen);

                if (g_player.isGameOver) {
                    state = STATE_GAMEOVER;
                    menuIndex = 0;
                }
            }
        } else {
            // Subtle living backdrop animation on main menu
            if (state == STATE_MENU) {
                g_world.update(delta * 0.7f, g_player.z, false, false, true, 0.0f);
            }

            bool touchTriggered = false;
            MenuAction act = g_hud.handleMenuInput(state, in, menuIndex, optionsFromPause, touchTriggered);
            (void)touchTriggered;
            switch (act) {
                case MACT_START_GAME:
                    startFreshRun();
                    state = STATE_PLAYING;
                    break;
                case MACT_OPEN_OPTIONS:
                    optionsFromPause = (state == STATE_PAUSED);
                    state = STATE_OPTIONS;
                    menuIndex = 0;
                    break;
                case MACT_CLOSE_OPTIONS:
                    state = optionsFromPause ? STATE_PAUSED : STATE_MENU;
                    menuIndex = 0;
                    break;
                case MACT_RESUME:
                    state = STATE_PLAYING;
                    break;
                case MACT_RESTART:
                    startFreshRun();
                    state = STATE_PLAYING;
                    break;
                case MACT_MAIN_MENU:
                    startFreshRun();
                    state = STATE_MENU;
                    menuIndex = 0;
                    break;
                case MACT_TOGGLE_LANG:
                    g_settings.lang = (g_settings.lang == LANG_PT) ? LANG_EN : LANG_PT;
                    break;
                case MACT_TOGGLE_SOUND:
                    g_settings.soundEnabled = !g_settings.soundEnabled;
                    g_audio.setEnabled(g_settings.soundEnabled);
                    break;
                case MACT_TOGGLE_MINIMAP:
                    g_settings.minimapEnabled = !g_settings.minimapEnabled;
                    break;
                case MACT_EXIT_APP:
                    shouldExit = true;
                    break;
                default:
                    break;
            }
        }

        float slider3D = osGet3DSliderState();

        // Render both screens in a single synchronized PICA200 frame (60 FPS VBlank target)
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
            g_renderer.renderTopScreen(g_world, g_player, slider3D);
            g_hud.renderBottomScreen(state, g_world, g_player, g_settings, slider3D, menuIndex, optionsFromPause);
        C3D_FrameEnd(0);
    }

    g_hud.shutdown();
    g_renderer.shutdown();
    g_audio.shutdown();
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
