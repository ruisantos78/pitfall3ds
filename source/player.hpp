#pragma once
#include <cstdint>
#include "types.hpp"

struct World;

struct Player {
    // Spatial state
    float z = 0.0f;
    float y = 0.0f;
    float vy = 0.0f;
    float vz = 0.0f;
    bool isGrounded = true;

    // Camera state
    float camY = EYE_HEIGHT;
    float camRotX = -0.04f;
    float camRotY = 0.0f;
    float camRotZ = 0.0f;
    float targetRotY = 0.0f; // 0 = north (-Z), PI = south (+Z)
    float fov = BASE_FOV;

    // Arms animation
    float armPosL[3] = {-0.45f, -1.08f, -0.30f};
    float armPosR[3] = { 0.45f, -1.08f, -0.30f};
    float armRotXL = 2.08f;
    float armRotXR = 2.08f;
    float armElbowL = -1.20f;
    float armElbowR = -1.20f;
    float armYawL = 0.05f;
    float armYawR = 0.05f;
    float armRollL = 0.14f;
    float armRollR = 0.14f;
    bool showGripBar = false;
    float bobTimer = 0.0f;
    float lastBobSin = 0.0f;
    float idleTimer = 0.0f;

    // Vine state
    int attachedVineIdx = -1;
    int ignoredVineIdx = -1;
    float justReleasedVineTimer = 0.0f;
    float crocBiteGraceTimer = 0.0f;

    // Warp state
    bool warpActive = false;
    int warpDirSign = -1;
    float warpTargetZ = 0.0f;

    // Tunnel / ladder state
    bool inTunnel = false;
    int8_t climbing = 0; // 0=none, -1=down, +1=up
    float climbZ = 0.0f;
    float climbGrace = 0.0f;
    int lastSurfaceHoleScreen = -999999;

    // Game stats
    int32_t score = 2000;
    int32_t lives = 3;
    float timeRemaining = GAME_TIMER_SECONDS;
    int32_t treasuresCollected = 0;
    bool isGameOver = false;
    bool gameOverPending = false;
    bool isDying = false;
    float deathTimer = 0.0f;
    DeathReason deathReason = DEATH_NONE;
    DeathReason ceilDeathReason = DEATH_CAVE;
    bool diedInTunnel = false;
    bool newRecord = false;

    // Tripping state
    float tripCooldown = 0.0f;
    bool isTripped = false;
    int trippingHazardIdx = -1;
    float tripStandTimer = 0.0f;

    // Respawn checkpoint
    bool hasCheckpoint = false;
    float checkpointZ = 0.0f;
    bool respawnDrop = false;

    void reset();
    void update(float delta, const InputState& in, World& world, Settings& settings);

    // Helpers
    void die(DeathReason reason, Settings& settings);
    void respawn(World& world);
    void toggleFacing();
    float deathFadeFactor() const; // 1.0 = fully visible, 0.0 = black

private:
    void updateNormalMovement(float delta, const InputState& in, World& world, Settings& settings);
    void updateAttachedVine(float delta, const InputState& in, World& world);
    void checkVineGrab(const World& world);
    bool tryVineTransfer(const World& world);
    void releaseVine(const World& world);
    void checkCollisions(World& world, Settings& settings);
    void updateArmsAndCamera(float delta, bool peekHeld, bool headBobEnabled);
    float getSurfaceElevation(World& world, float qz, Settings& settings);
    int getCrocodileAt(const World& world, float qz) const;
    int getLadderShaftAt(const World& world, float qz, float margin) const;
    int getDropShaftAt(const World& world, float qz) const;
    bool isOverPit(const World& world, float qz) const;
    bool isRespawnGroundSafe(const World& world, float qz) const;
    bool isRespawnClearOfHazards(const World& world, float qz) const;
    bool isTunnelRespawnClear(const World& world, float qz) const;
    float findSafeRespawnZ(const World& world, float baseZ, int screenIndex) const;
    float findSafeTunnelRespawnZ(const World& world, float baseZ) const;
};
