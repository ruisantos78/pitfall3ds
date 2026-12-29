#pragma once
#include <cstdint>
#include <cmath>
#include <cstddef>

// World constants matching pitfall3d/src/WorldConstants.js & player/constants.js
constexpr float SCREEN_LENGTH = 60.0f;
constexpr float PATH_WIDTH    = 8.0f;
constexpr float TUNNEL_FLOOR_Y = -12.0f;
constexpr float CEIL_TOP_Y     = -7.0f;
constexpr float PIT_FLOOR_Y    = -1.0f;

constexpr float GRAVITY        = 28.0f;
constexpr float JUMP_VELOCITY  = 10.5f;
constexpr float RUN_SPEED      = 9.0f;
constexpr float EYE_HEIGHT     = 2.2f;
constexpr float CLIMB_SPEED    = 7.0f;
constexpr float RESPAWN_DROP_HEIGHT = 12.0f;

constexpr float TUNNEL_SPEED_MULT       = 1.0f;
constexpr float EMPTY_TUNNEL_SPEED_MULT = 6.0f;
constexpr float TUNNEL_BRAKE_DECEL      = 35.0f;
constexpr float WARP_SPEED              = 60.0f;
constexpr float WARP_STOP_MARGIN        = 6.0f;
constexpr float WARP_MIN_DIST           = 25.0f;
constexpr float WARP_FOV                = 95.0f;
constexpr float BASE_FOV                = 65.0f; // Comfortable 3DS top screen 1st-person FOV
constexpr float GAME_TIMER_SECONDS      = 2400.0f; // 40:00 game timer
constexpr float CROC_BITE_GRACE_DURATION = 1.0f;
constexpr float ROLLING_CYCLE           = 7.4f;

constexpr int TOP_SCREEN_W = 400;
constexpr int TOP_SCREEN_H = 240;
constexpr int BOT_SCREEN_W = 320;
constexpr int BOT_SCREEN_H = 240;

constexpr int KEEP_SCREENS_BEHIND = 1;
constexpr int KEEP_SCREENS_AHEAD  = 2;
constexpr int MAX_ACTIVE_SCREENS  = 6;

enum GameState : uint8_t {
    STATE_MENU = 0,
    STATE_OPTIONS,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_GAMEOVER
};

enum Lang : uint8_t {
    LANG_PT = 0,
    LANG_EN = 1
};

enum DeathReason : uint8_t {
    DEATH_NONE = 0,
    DEATH_LIFE_LOST,
    DEATH_TIME_UP,
    DEATH_CROC_BITE,
    DEATH_CROC_MOUTH,
    DEATH_QUICKSAND,
    DEATH_ABYSS,
    DEATH_FIRE,
    DEATH_SPIKES,
    DEATH_CAVE,
    DEATH_SCORPION,
    DEATH_SNAKE
};

struct ColorRGBA {
    float r, g, b, a;
};

static inline ColorRGBA hexToRGBA(uint32_t hex, float a = 1.0f) {
    return {
        ((hex >> 16) & 0xFF) / 255.0f,
        ((hex >> 8)  & 0xFF) / 255.0f,
        (hex & 0xFF)         / 255.0f,
        a
    };
}

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static inline float minf(float a, float b) { return a < b ? a : b; }
static inline float maxf(float a, float b) { return a > b ? a : b; }

static inline uint32_t makeU32Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
}

struct Settings {
    Lang lang = LANG_EN;
    bool soundEnabled = true;
    bool minimapEnabled = true;
    bool headBobEnabled = true;
    uint32_t highScore = 0;
};

struct InputState {
    bool moveForward = false;
    bool moveBackward = false;
    bool actionPressed = false;
    bool actionJustPressed = false;
    bool backJustPressed = false;
    bool turnJustPressed = false;
    bool pauseJustPressed = false;
    bool muteJustPressed = false;
    bool minimapJustPressed = false;
    bool peekHeld = false;
    bool navUp = false;
    bool navDown = false;
    bool navLeft = false;
    bool navRight = false;
    bool touchDown = false;
    bool touchJustDown = false;
    int  touchX = 0;
    int  touchY = 0;
};
