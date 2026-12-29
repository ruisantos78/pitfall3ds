#include "player.hpp"
#include "world.hpp"
#include "audio.hpp"
#include <cmath>
#include <cstdio>
#ifdef __3DS__
#include <sys/stat.h>
#endif

extern AudioSystem g_audio;

static constexpr float PI_F = 3.14159265358979f;

static void saveHighScore(uint32_t hs) {
#ifdef __3DS__
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/pitfall3d", 0777);
    FILE* f = fopen("sdmc:/3ds/pitfall3d/highscore.bin", "wb");
    if (f) {
        fwrite(&hs, sizeof(hs), 1, f);
        fclose(f);
    }
#else
    (void)hs;
#endif
}

void Player::reset() {
    z = 0.0f;
    y = 0.0f;
    vy = 0.0f;
    vz = 0.0f;
    isGrounded = true;

    camY = EYE_HEIGHT;
    camRotX = -0.04f;
    camRotY = 0.0f;
    camRotZ = 0.0f;
    targetRotY = 0.0f;
    fov = BASE_FOV;

    armPosL[0] = -0.45f; armPosL[1] = -1.08f; armPosL[2] = -0.30f;
    armPosR[0] =  0.45f; armPosR[1] = -1.08f; armPosR[2] = -0.30f;
    armRotXL = armRotXR = 2.08f;
    armElbowL = armElbowR = -1.20f;
    armYawL = armYawR = 0.05f;
    armRollL = armRollR = 0.14f;
    showGripBar = false;
    bobTimer = 0.0f;
    lastBobSin = 0.0f;
    idleTimer = 0.0f;

    attachedVineIdx = -1;
    ignoredVineIdx = -1;
    justReleasedVineTimer = 0.0f;
    crocBiteGraceTimer = 0.0f;

    warpActive = false;
    inTunnel = false;
    climbing = 0;
    climbZ = 0.0f;
    climbGrace = 0.0f;
    lastSurfaceHoleScreen = -999999;

    score = 2000;
    lives = 3;
    timeRemaining = GAME_TIMER_SECONDS;
    treasuresCollected = 0;
    isGameOver = false;
    gameOverPending = false;
    isDying = false;
    deathTimer = 0.0f;
    deathReason = DEATH_NONE;
    ceilDeathReason = DEATH_CAVE;
    diedInTunnel = false;
    newRecord = false;

    tripCooldown = 0.0f;
    isTripped = false;
    trippingHazardIdx = -1;
    tripStandTimer = 0.0f;

    hasCheckpoint = false;
    checkpointZ = 0.0f;
    respawnDrop = false;
}

float Player::deathFadeFactor() const {
    if (!isDying) return 1.0f;
    return clampf(deathTimer / 1.2f, 0.0f, 1.0f);
}

void Player::toggleFacing() {
    if (isGameOver) return;
    targetRotY = (targetRotY == 0.0f) ? PI_F : 0.0f;
}

void Player::die(DeathReason reason, Settings& settings) {
    if (isDying || isGameOver) return;
    isDying = true;
    deathTimer = 1.2f;
    lives--;
    deathReason = reason;
    diedInTunnel = inTunnel;
    crocBiteGraceTimer = 0.0f;
    warpActive = false;

    attachedVineIdx = -1;
    ignoredVineIdx = -1;
    showGripBar = false;

    if (lives <= 0) {
        lives = 0;
        gameOverPending = true;
        if ((uint32_t)score > settings.highScore) {
            settings.highScore = (uint32_t)score;
            newRecord = true;
            saveHighScore(settings.highScore);
        }
        g_audio.playGameOver();
    } else {
        g_audio.playLifeLost();
    }
}

void Player::update(float delta, const InputState& in, World& world, Settings& settings) {
    if (isGameOver) return;

    if (isDying) {
        deathTimer -= delta;
        camY = maxf(0.2f, camY - delta * 2.5f);
        if (deathTimer <= 0.0f) {
            if (gameOverPending) {
                isDying = false;
                gameOverPending = false;
                isGameOver = true;
            } else {
                respawn(world);
            }
        }
        return;
    }

    if (in.turnJustPressed) {
        toggleFacing();
    }

    if (tripCooldown > 0.0f) tripCooldown -= delta;
    if (justReleasedVineTimer > 0.0f) justReleasedVineTimer -= delta;
    if (crocBiteGraceTimer > 0.0f) crocBiteGraceTimer -= delta;
    idleTimer += delta;

    timeRemaining -= delta;
    if (timeRemaining <= 0.0f) {
        timeRemaining = 0.0f;
        die(DEATH_TIME_UP, settings);
        return;
    }

    if (attachedVineIdx >= 0) {
        updateAttachedVine(delta, in, world);
        return;
    }

    updateNormalMovement(delta, in, world, settings);

    if (isDying) return;
    if (isTripped) {
        updateArmsAndCamera(delta, in.peekHeld, settings.headBobEnabled);
        return;
    }

    // Open croc snout check
    if (isGrounded && fabsf(y - 0.35f) < 0.25f) {
        int ci = getCrocodileAt(world, z);
        if (ci >= 0 && world.crocs[ci].isOpen && z > world.crocs[ci].z + 0.65f && crocBiteGraceTimer <= 0.0f) {
            g_audio.playChomp();
            die(DEATH_CROC_BITE, settings);
            return;
        }
    }

    // Disappearing quicksand beneath feet
    if (!inTunnel && isGrounded && y <= 0.1f) {
        for (int i = 0; i < MAX_OPENING_PITS; i++) {
            if (!world.openingPits[i].active) continue;
            if (world.isQuicksandOpenAt(world.openingPits[i], z)) {
                g_audio.playSink();
                die(DEATH_QUICKSAND, settings);
                return;
            }
        }
    }

    if (climbing == 0) {
        checkVineGrab(world);
        checkCollisions(world, settings);
    }

    if (!isDying) {
        updateArmsAndCamera(delta, in.peekHeld, settings.headBobEnabled);
    }
}

void Player::updateNormalMovement(float delta, const InputState& in, World& world, Settings& settings) {
    // Ladder climb animation
    if (climbing != 0) {
        vz = 0.0f;
        vy = 0.0f;
        z = climbZ;
        float targetY = (climbing < 0) ? TUNNEL_FLOOR_Y : 0.0f;
        float dir = (targetY >= y) ? 1.0f : -1.0f;
        y += dir * CLIMB_SPEED * delta;
        if ((dir <= 0.0f && y <= targetY) || (dir > 0.0f && y >= targetY)) {
            y = targetY;
            inTunnel = (climbing < 0);
            climbing = 0;
            isGrounded = true;
            if (!inTunnel) climbGrace = 1.0f;
            g_audio.playGroundThud();
        } else {
            isGrounded = false;
        }
        camY = y + EYE_HEIGHT;
        return;
    }
    if (climbGrace > 0.0f) climbGrace -= delta;

    // Tripped / kneeling
    if (isTripped) {
        vz = 0.0f;
        vy = 0.0f;
        tripStandTimer += delta;
        float sy = getSurfaceElevation(world, z, settings);
        if (sy > -5.0f) { y = sy; isGrounded = true; }

        bool passed = false;
        if (trippingHazardIdx >= 0 && world.hazards[trippingHazardIdx].active) {
            const ActiveHazard& haz = world.hazards[trippingHazardIdx];
            if (haz.type == HAZ_ROLLING_LOG && haz.poolIdx >= 0) {
                const ActiveRollingLog& rl = world.rollingLogs[haz.poolIdx];
                if (rl.z > z + 1.2f || rl.falling || rl.fallingIntoPit || rl.waiting) passed = true;
            } else if (tripStandTimer >= 0.6f) {
                passed = true;
            }
        } else if (tripStandTimer >= 0.6f) {
            passed = true;
        }
        if (tripStandTimer >= 1.2f || in.actionJustPressed) passed = true;
        if (passed) {
            isTripped = false;
            trippingHazardIdx = -1;
            tripStandTimer = 0.0f;
        } else {
            return;
        }
    }

    float targetVz = 0.0f;
    float dir = (targetRotY == PI_F) ? 1.0f : -1.0f;
    int moveSign = (in.moveForward ? 1 : 0) - (in.moveBackward ? 1 : 0);

    bool hasTunnelNow = inTunnel;
    int tunnelScreenNow = hasTunnelNow ? (int)floorf(-z / SCREEN_LENGTH) : 0;

    auto isTunnelScreenInteresting = [&](int s) -> bool {
        if (hasTunnelNow && world.corridor.active) {
            return world.corridor.isRoomInteresting(screenRoom(s));
        }
        ScreenType t = getScreenType(s);
        if (t == SCR_HOLE_SINGLE || t == SCR_HOLE_TRIPLE) return true;
        for (const auto& h : world.hazards) {
            if (h.active && h.type == HAZ_SCORPION && h.screenIndex == -1 &&
                (int)floorf(-h.baseZ / SCREEN_LENGTH) == s) return true;
        }
        return false;
    };

    // Cancel running warp if needed
    if (warpActive) {
        bool pushingAgainst = (moveSign != 0 && ((int)dir * moveSign) != warpDirSign);
        bool wallAhead = false;
        for (const auto& wl : world.tunnelWalls) {
            if (!wl.active) continue;
            float gap = (warpDirSign < 0) ? (z - wl.z) : (wl.z - z);
            if (gap > 0.0f && gap < 3.0f) { wallAhead = true; break; }
        }
        if (!inTunnel || climbing != 0 || pushingAgainst || wallAhead) warpActive = false;
    }

    // Engage warp on empty tunnel screens
    if (!warpActive && inTunnel && climbing == 0 && moveSign != 0 &&
        !isTunnelScreenInteresting(tunnelScreenNow)) {
        int travel = (int)dir * moveSign;
        int step = (travel < 0) ? 1 : -1;
        for (int k = 1; k <= 10; k++) {
            int cand = tunnelScreenNow + step * k;
            if (isTunnelScreenInteresting(cand)) {
                float edge = (travel < 0) ? -cand * SCREEN_LENGTH : -(cand + 1) * SCREEN_LENGTH;
                float distToEdge = (travel < 0) ? (z - edge) : (edge - z);
                if (distToEdge - WARP_STOP_MARGIN > WARP_MIN_DIST) {
                    warpActive = true;
                    warpDirSign = travel;
                    warpTargetZ = (travel < 0) ? (edge + WARP_STOP_MARGIN) : (edge - WARP_STOP_MARGIN);
                }
                break;
            }
        }
    }

    if (warpActive) {
        float remain = (warpDirSign < 0) ? (z - warpTargetZ) : (warpTargetZ - z);
        if (remain <= 0.3f) {
            z = warpTargetZ;
            vz = warpDirSign * RUN_SPEED;
            targetVz = vz;
            warpActive = false;
        } else {
            float wt = minf(WARP_SPEED, sqrtf(RUN_SPEED * RUN_SPEED + 2.0f * TUNNEL_BRAKE_DECEL * remain));
            targetVz = warpDirSign * wt;
        }
    } else {
        float paceMult = 1.0f;
        if (inTunnel) {
            if (isTunnelScreenInteresting(tunnelScreenNow)) {
                paceMult = TUNNEL_SPEED_MULT;
            } else {
                paceMult = EMPTY_TUNNEL_SPEED_MULT;
                if (moveSign != 0) {
                    int travel = (int)dir * moveSign;
                    int step = (travel < 0) ? 1 : -1;
                    for (int k = 1; k <= 10; k++) {
                        int cand = tunnelScreenNow + step * k;
                        if (isTunnelScreenInteresting(cand)) {
                            float edge = (travel < 0) ? -cand * SCREEN_LENGTH : -(cand + 1) * SCREEN_LENGTH;
                            float dist = ((travel < 0) ? (z - edge) : (edge - z)) - WARP_STOP_MARGIN;
                            float allowed = (dist <= 0.0f)
                                ? RUN_SPEED
                                : sqrtf(RUN_SPEED * RUN_SPEED + 2.0f * TUNNEL_BRAKE_DECEL * dist);
                            paceMult = clampf(allowed / RUN_SPEED, TUNNEL_SPEED_MULT, EMPTY_TUNNEL_SPEED_MULT);
                            break;
                        }
                    }
                }
            }
        }
        float pace = RUN_SPEED * paceMult;
        if (in.moveForward)  targetVz += pace * dir;
        if (in.moveBackward) targetVz -= pace * dir;
    }

    float accelRate = warpActive ? 4.0f : 15.0f;
    vz = lerpf(vz, targetVz, minf(1.0f, delta * accelRate));
    float prevZ = z;
    z += vz * delta;

    // Swept brick wall collisions underground
    bool isUnderground = inTunnel || climbing < 0 || y < -2.0f;
    if (isUnderground) {
        int activeWalls = 0;
        float wPos[MAX_TUNNEL_WALLS];
        for (const auto& wl : world.tunnelWalls) {
            if (!wl.active) continue;
            wPos[activeWalls++] = wl.z;
            float lo = wl.z - 1.1f;
            float hi = wl.z + 1.1f;
            bool movingFwd = (z < prevZ);
            bool entering = movingFwd ? (prevZ >= hi && z < hi) : (prevZ <= lo && z > lo);
            bool inside = (prevZ > lo && prevZ < hi);
            if (entering || inside) {
                z = movingFwd ? hi : lo;
                vz = 0.0f;
            }
        }
        if (activeWalls >= 2) {
            float mn = minf(wPos[0], wPos[1]) + 1.1f;
            float mx = maxf(wPos[0], wPos[1]) - 1.1f;
            if (mn < mx && (z < mn || z > mx)) {
                z = clampf(z, mn, mx);
                vz = 0.0f;
            }
        }
    }

    // Screen boundary checkpoint & tunnel corridor pre-activation
    int prevK = (int)floorf(-prevZ / SCREEN_LENGTH);
    int newK  = (int)floorf(-z / SCREEN_LENGTH);
    if (newK > prevK) {
        hasCheckpoint = true;
        checkpointZ = -newK * SCREEN_LENGTH - 4.0f;
    } else if (newK < prevK) {
        hasCheckpoint = true;
        checkpointZ = -(newK + 1) * SCREEN_LENGTH + 4.0f;
    }

    if (!inTunnel && climbing == 0) {
        ScreenType st = getScreenType(newK);
        bool isHole = (st == SCR_HOLE_SINGLE || st == SCR_HOLE_TRIPLE);
        if (isHole && lastSurfaceHoleScreen != newK) {
            world.activateTunnelCorridor(newK);
            lastSurfaceHoleScreen = newK;
        } else if (!isHole && lastSurfaceHoleScreen != -999999) {
            world.deactivateTunnelCorridor();
            lastSurfaceHoleScreen = -999999;
        }
    }

    // Action button: jump or climb ladder up
    if (in.actionJustPressed) {
        if (inTunnel) {
            int si = getLadderShaftAt(world, z, 1.6f);
            if (si >= 0 && world.hazards[si].ladderVisible) {
                climbing = 1;
                climbZ = world.hazards[si].centerZ;
                isGrounded = false;
                vz = 0.0f;
                vy = 0.0f;
                return;
            }
        }
        if (isGrounded) {
            vy = JUMP_VELOCITY;
            isGrounded = false;
            g_audio.playJump();
        }
    }

    // Gravity
    if (!isGrounded) {
        vy -= GRAVITY * delta;
        y += vy * delta;
    }

    // Automatically catch an underground ladder when jumping into it
    if (inTunnel && climbing == 0 && !isGrounded && y > TUNNEL_FLOOR_Y + 0.05f) {
        int si = getLadderShaftAt(world, z, 1.0f);
        if (si >= 0 && world.hazards[si].ladderVisible) {
            climbing = 1;
            climbZ = world.hazards[si].centerZ;
            isGrounded = false;
            vz = 0.0f;
            vy = 0.0f;
            return;
        }
    }

    float sy = getSurfaceElevation(world, z, settings);
    if (isDying) return;

    if (y <= sy) {
        if (sy > -5.0f || sy == TUNNEL_FLOOR_Y) {
            if (sy == CEIL_TOP_Y) {
                y = CEIL_TOP_Y;
                g_audio.playTrip();
                die(ceilDeathReason, settings);
                return;
            }
            bool fellFast = (vy < -8.0f);
            y = sy;
            vy = 0.0f;
            isGrounded = true;
            if (sy == TUNNEL_FLOOR_Y) {
                inTunnel = true;
                if (fellFast) g_audio.playGroundThud();
            }
            ignoredVineIdx = -1;
            if (respawnDrop) {
                respawnDrop = false;
                g_audio.playGroundThud();
            }
        } else if (y < -25.0f) {
            respawn(world);
            return;
        }
    } else {
        isGrounded = false;
    }

    // Walking into ladder / drop shaft on foot
    if (!inTunnel && climbing == 0 && isGrounded && y < 0.2f && vy <= 0.0f && climbGrace <= 0.0f) {
        int si = getLadderShaftAt(world, z, 0.0f);
        if (si >= 0) {
            climbing = -1;
            inTunnel = true;
            climbZ = world.hazards[si].centerZ;
            isGrounded = false;
            vz = 0.0f;
            vy = 0.0f;
            return;
        }
        int di = getDropShaftAt(world, z);
        if (di >= 0) {
            isGrounded = false;
            z = world.hazards[di].centerZ;
            vz = 0.0f;
            y = -0.35f;
            vy = -2.0f;
            score = score > 100 ? score - 100 : 0;
            g_audio.playHoleFall();
            return;
        }
    }
}

int Player::getLadderShaftAt(const World& world, float qz, float margin) const {
    for (int i = 0; i < MAX_HAZARDS; i++) {
        const auto& h = world.hazards[i];
        if (h.active && h.type == HAZ_LADDER_SHAFT && h.hasLadder &&
            qz >= h.minZ - margin && qz <= h.maxZ + margin) return i;
    }
    return -1;
}

int Player::getDropShaftAt(const World& world, float qz) const {
    for (int i = 0; i < MAX_HAZARDS; i++) {
        const auto& h = world.hazards[i];
        if (h.active && h.type == HAZ_LADDER_SHAFT && !h.hasLadder &&
            qz >= h.minZ && qz <= h.maxZ) return i;
    }
    return -1;
}

int Player::getCrocodileAt(const World& world, float qz) const {
    int closest = -1;
    float minD = 999999.0f;
    for (int i = 0; i < MAX_CROCS; i++) {
        if (!world.crocs[i].active) continue;
        float d = fabsf(qz - world.crocs[i].z);
        if (d < minD) { minD = d; closest = i; }
    }
    if (closest >= 0 && qz >= world.crocs[closest].z - 1.2f && qz <= world.crocs[closest].z + 2.8f) {
        return closest;
    }
    return -1;
}

bool Player::isOverPit(const World& world, float qz) const {
    for (const auto& h : world.hazards) {
        if (!h.active) continue;
        if ((h.type == HAZ_LADDER_SHAFT || h.type == HAZ_TARPIT ||
             h.type == HAZ_WATER || h.type == HAZ_LOG_EXIT_PIT) &&
            qz <= h.maxZ && qz >= h.minZ) return true;
    }
    for (const auto& p : world.openingPits) {
        if (!p.active) continue;
        if (fabsf(qz - p.z) < p.radius && world.isQuicksandOpenAt(p, qz)) return true;
    }
    return false;
}

float Player::getSurfaceElevation(World& world, float qz, Settings& settings) {
    if (inTunnel) return TUNNEL_FLOOR_Y;

    if (climbing == 0 && y < -2.5f && y > TUNNEL_FLOOR_Y + 0.5f) {
        if (getLadderShaftAt(world, qz, 0.0f) >= 0 || getDropShaftAt(world, qz) >= 0) {
            return TUNNEL_FLOOR_Y;
        }
        ceilDeathReason = DEATH_CAVE;
        for (const auto& h : world.hazards) {
            if (h.active && (h.type == HAZ_TARPIT || h.type == HAZ_WATER) && qz <= h.maxZ && qz >= h.minZ) {
                ceilDeathReason = DEATH_ABYSS;
                break;
            }
        }
        if (ceilDeathReason == DEATH_CAVE) {
            for (const auto& p : world.openingPits) {
                if (p.active && fabsf(qz - p.z) < p.radius && world.isQuicksandOpenAt(p, qz)) {
                    ceilDeathReason = DEATH_ABYSS;
                    break;
                }
            }
        }
        return CEIL_TOP_Y;
    }

    for (const auto& h : world.hazards) {
        if (h.active && h.type == HAZ_LADDER_SHAFT && qz <= h.maxZ && qz >= h.minZ) {
            return (y < -0.3f) ? TUNNEL_FLOOR_Y : 0.0f;
        }
    }

    for (const auto& h : world.hazards) {
        if (!h.active) continue;
        if ((h.type == HAZ_TARPIT || h.type == HAZ_WATER) && qz <= h.maxZ && qz >= h.minZ) {
            if (h.type == HAZ_WATER) {
                int ci = getCrocodileAt(world, qz);
                if (ci >= 0) {
                    bool isOnMouth = (qz > world.crocs[ci].z + 0.65f);
                    if (world.crocs[ci].isOpen && isOnMouth && crocBiteGraceTimer <= 0.0f) {
                        g_audio.playChomp();
                        die(DEATH_CROC_MOUTH, settings);
                        return -10.0f;
                    }
                    return 0.35f;
                }
            }
            if (y <= PIT_FLOOR_Y) {
                g_audio.playSink();
                die(DEATH_ABYSS, settings);
            }
            return PIT_FLOOR_Y;
        }
    }

    for (const auto& p : world.openingPits) {
        if (!p.active) continue;
        if (fabsf(qz - p.z) < p.radius) {
            if (world.isQuicksandOpenAt(p, qz)) {
                if (y <= PIT_FLOOR_Y) {
                    g_audio.playSink();
                    die(DEATH_QUICKSAND, settings);
                }
                return PIT_FLOOR_Y;
            }
            return 0.0f;
        }
    }

    for (const auto& h : world.hazards) {
        if (h.active && h.type == HAZ_LOG_EXIT_PIT && qz >= h.minZ && qz <= h.maxZ) {
            if (y <= PIT_FLOOR_Y) {
                g_audio.playTrip();
                die(DEATH_SPIKES, settings);
            }
            return PIT_FLOOR_Y;
        }
    }

    return 0.0f;
}

void Player::checkVineGrab(const World& world) {
    if (justReleasedVineTimer > 0.0f || isGrounded || inTunnel || y < -2.0f) return;
    for (int i = 0; i < MAX_VINES; i++) {
        if (!world.vines[i].active || i == ignoredVineIdx) continue;
        float tipY, tipZ;
        world.vines[i].getTipWorld(tipY, tipZ);
        if (fabsf(z - tipZ) < 2.2f && fabsf((y + EYE_HEIGHT) - tipY) < 2.4f) {
            attachedVineIdx = i;
            ignoredVineIdx = -1;
            isGrounded = false;
            vy = 0.0f;
            vz = 0.0f;
            g_audio.playTarzanYell();
            break;
        }
    }
}

void Player::updateAttachedVine(float delta, const InputState& in, World& world) {
    (void)delta;
    if (attachedVineIdx < 0 || !world.vines[attachedVineIdx].active) {
        attachedVineIdx = -1;
        return;
    }
    const ActiveVine& v = world.vines[attachedVineIdx];
    float tipY, tipZ;
    v.getTipWorld(tipY, tipZ);
    z = tipZ;
    y = maxf(0.0f, tipY - EYE_HEIGHT);

    if (in.actionJustPressed) {
        if (tryVineTransfer(world)) return;
        releaseVine(world);
        return;
    }

    camY = y + EYE_HEIGHT;
    camRotX = -v.angle * 0.4f;
    camRotZ = -sinf(v.angle) * 0.05f;
    camRotY = targetRotY;

    armPosL[0] = -0.44f; armPosL[1] = -0.24f; armPosL[2] = -0.24f;
    armPosR[0] =  0.44f; armPosR[1] = -0.24f; armPosR[2] = -0.24f;
    armRotXL = armRotXR = 2.22f;
    armElbowL = armElbowR = -1.50f;
    armYawL = armYawR = 0.32f;
    armRollL = armRollR = 0.0f;
    showGripBar = true;
}

bool Player::tryVineTransfer(const World& world) {
    int best = -1;
    float bestDist = 9999.0f;
    for (int i = 0; i < MAX_VINES; i++) {
        if (!world.vines[i].active || i == attachedVineIdx || i == ignoredVineIdx) continue;
        float tipY, tipZ;
        world.vines[i].getTipWorld(tipY, tipZ);
        float dz = fabsf(z - tipZ);
        float dy = fabsf((y + EYE_HEIGHT) - tipY);
        if (dz < 3.5f && dy < 3.0f && (dz + dy) < bestDist) {
            bestDist = dz + dy;
            best = i;
        }
    }
    if (best < 0) return false;
    ignoredVineIdx = attachedVineIdx;
    attachedVineIdx = best;
    vy = 0.0f;
    vz = 0.0f;
    g_audio.playTarzanYell();
    return true;
}

void Player::releaseVine(const World& world) {
    if (attachedVineIdx < 0) return;
    const ActiveVine& v = world.vines[attachedVineIdx];
    float omega = v.maxAngle * v.speed * cosf(v.time);
    float swingVz = -v.length * cosf(v.angle) * omega;
    if (swingVz < 0.0f) vz = minf(swingVz * 1.3f, -11.0f);
    else vz = clampf(swingVz * 1.2f, -16.0f, 16.0f);
    vy = 5.2f;
    isGrounded = false;
    justReleasedVineTimer = 0.35f;
    crocBiteGraceTimer = CROC_BITE_GRACE_DURATION;
    ignoredVineIdx = attachedVineIdx;
    attachedVineIdx = -1;
    showGripBar = false;
    g_audio.playRelease();
}

void Player::checkCollisions(World& world, Settings& settings) {
    for (int i = 0; i < MAX_HAZARDS; i++) {
        const auto& h = world.hazards[i];
        if (!h.active) continue;
        if (h.type == HAZ_LOG || h.type == HAZ_ROLLING_LOG) {
            float hz = h.z;
            if (h.type == HAZ_ROLLING_LOG) {
                if (h.poolIdx < 0) continue;
                const auto& rl = world.rollingLogs[h.poolIdx];
                if (!rl.active || rl.waiting || rl.falling || rl.fallingIntoPit) continue;
                hz = rl.z;
            }
            if (fabsf(y - 0.45f) > 3.0f) continue;
            if (isOverPit(world, hz)) continue;
            if (fabsf(z - hz) < 1.0f && y < 0.75f && tripCooldown <= 0.0f) {
                tripCooldown = 1.0f;
                isTripped = true;
                trippingHazardIdx = i;
                tripStandTimer = 0.0f;
                score = score > 100 ? score - 100 : 0;
                g_audio.playTrip();
                vz = 0.0f;
            }
        } else if (h.type == HAZ_FIRE) {
            if (fabsf(z - h.z) < 1.1f && fabsf(y) < 0.9f) {
                g_audio.playTrip();
                die(DEATH_FIRE, settings);
                return;
            }
        } else if (h.type == HAZ_SNAKE) {
            if (fabsf(z - h.z) < 1.1f && fabsf(y) < 0.9f) {
                g_audio.playTrip();
                die(DEATH_SNAKE, settings);
                return;
            }
        } else if (h.type == HAZ_SCORPION) {
            if (fabsf(z - h.z) < 1.1f && fabsf(y - h.baseY) < 0.9f) {
                g_audio.playTrip();
                die(DEATH_SCORPION, settings);
                return;
            }
        }
    }

    for (auto& tr : world.treasures) {
        if (!tr.active || tr.collected) continue;
        if (fabsf(z - tr.z) < 1.4f && fabsf(y - tr.y) < 2.0f) {
            world.claimTreasure(tr);
            score += (int32_t)tr.points;
            treasuresCollected++;
            g_audio.playTreasure();
        }
    }
}

void Player::updateArmsAndCamera(float delta, bool peekHeld, bool headBobEnabled) {
    bool isMoving = fabsf(vz) > 0.5f;
    showGripBar = false;

    auto lerpArm = [&](float* pos, float& rotX, float& elbow, float& yaw, float& roll,
                       float tx, float ty, float tz, float tRotX, float tElbow, float tYaw, float tRoll,
                       float speed) {
        float t = minf(1.0f, delta * speed);
        pos[0] = lerpf(pos[0], tx, t);
        pos[1] = lerpf(pos[1], ty, t);
        pos[2] = lerpf(pos[2], tz, t);
        rotX   = lerpf(rotX, tRotX, t);
        elbow  = lerpf(elbow, tElbow, t);
        yaw    = lerpf(yaw, tYaw, t);
        roll   = lerpf(roll, tRoll, t);
    };

    // Hidden idle pose below the bottom edge of the screen
    const float idlePosX = 0.45f, idlePosY = -1.08f, idlePosZ = -0.30f;
    const float idleRotX = 2.08f, idleElbow = -1.20f, idleYaw = 0.05f, idleRoll = 0.14f;

    if (isTripped) {
        float targetY = y + 1.2f;
        camY = lerpf(camY, targetY, minf(1.0f, delta * 10.0f));
        camRotX = lerpf(camRotX, -0.15f, minf(1.0f, delta * 10.0f));
        camRotZ = 0.0f;
        camRotY = lerpf(camRotY, targetRotY, minf(1.0f, delta * 15.0f));
        lerpArm(armPosL, armRotXL, armElbowL, armYawL, armRollL,
                -idlePosX, idlePosY, idlePosZ, idleRotX, idleElbow, idleYaw, idleRoll, 14.0f);
        lerpArm(armPosR, armRotXR, armElbowR, armYawR, armRollR,
                 idlePosX, idlePosY, idlePosZ, idleRotX, idleElbow, idleYaw, idleRoll, 14.0f);
        return;
    }

    float bobY = 0.0f, bobPitch = 0.0f;
    if (isMoving && isGrounded) {
        bobTimer += delta * (warpActive ? 15.0f : 12.0f);
        float bs = sinf(bobTimer);
        if (headBobEnabled) {
            bobY = bs * 0.05f;
            bobPitch = bs * 0.015f;
        }
        if ((lastBobSin >= 0.0f && bs < 0.0f) || (lastBobSin < 0.0f && bs >= 0.0f)) {
            g_audio.playStep();
        }
        lastBobSin = bs;
    } else {
        bobTimer = 0.0f;
        lastBobSin = 0.0f;
    }

    float targetFov = warpActive ? WARP_FOV : BASE_FOV;
    if (fabsf(fov - targetFov) > 0.05f) {
        fov = lerpf(fov, targetFov, minf(1.0f, delta * (warpActive ? 3.0f : 5.0f)));
    }

    float peekPitch = peekHeld ? -0.32f : 0.0f;
    camY = lerpf(camY, y + EYE_HEIGHT + bobY, minf(1.0f, delta * 12.0f));
    camRotX = lerpf(camRotX, -0.04f + bobPitch + peekPitch, minf(1.0f, delta * 12.0f));
    camRotZ = 0.0f;
    camRotY = lerpf(camRotY, targetRotY, minf(1.0f, delta * 15.0f));

    if (!isGrounded && climbing == 0) {
        // Classic Pitfall jump: raise only the right fist while tucking the left arm away
        float vyNorm = clampf(vy / JUMP_VELOCITY, -0.7f, 1.0f);
        lerpArm(armPosL, armRotXL, armElbowL, armYawL, armRollL,
                -idlePosX, idlePosY, idlePosZ, idleRotX, idleElbow, idleYaw, idleRoll, 18.0f);
        lerpArm(armPosR, armRotXR, armElbowR, armYawR, armRollR,
                 0.48f, -0.30f + vyNorm * 0.05f, -0.24f,
                 1.65f + vyNorm * 0.18f, -0.82f - vyNorm * 0.08f, 0.22f, 0.14f, 18.0f);
    } else if (isGrounded && isMoving) {
        // Mirror's Edge-style bottom-up fist pump: elbows/sleeves stay below screen, only fists rise up
        float sL = sinf(bobTimer);
        float sR = -sL;
        float upL = maxf(0.0f, sL);
        float upR = maxf(0.0f, sR);
        float bobScale = warpActive ? 0.20f : 0.30f;
        lerpArm(armPosL, armRotXL, armElbowL, armYawL, armRollL,
                -(0.45f - upL * 0.03f), -0.88f + sL * 0.29f + bobY * bobScale, -0.30f,
                2.22f + sL * 0.14f, -1.16f + sL * 0.04f, 0.05f + upL * 0.05f, 0.14f + upL * 0.14f, 18.0f);
        lerpArm(armPosR, armRotXR, armElbowR, armYawR, armRollR,
                 (0.45f - upR * 0.03f), -0.88f + sR * 0.29f + bobY * bobScale, -0.30f,
                2.22f + sR * 0.14f, -1.16f + sR * 0.04f, 0.05f + upR * 0.05f, 0.14f + upR * 0.14f, 18.0f);
    } else {
        // Idle or climbing: keep both arms lowered out of view
        lerpArm(armPosL, armRotXL, armElbowL, armYawL, armRollL,
                -idlePosX, idlePosY, idlePosZ, idleRotX, idleElbow, idleYaw, idleRoll, 14.0f);
        lerpArm(armPosR, armRotXR, armElbowR, armYawR, armRollR,
                 idlePosX, idlePosY, idlePosZ, idleRotX, idleElbow, idleYaw, idleRoll, 14.0f);
    }
}

bool Player::isRespawnGroundSafe(const World& world, float qz) const {
    for (const auto& h : world.hazards) {
        if (!h.active) continue;
        if (h.type == HAZ_TARPIT || h.type == HAZ_WATER || h.type == HAZ_LADDER_SHAFT) {
            if (qz <= h.maxZ && qz >= h.minZ) return false;
        } else if (h.type == HAZ_LOG_EXIT_PIT) {
            if (qz >= h.minZ - 1.0f && qz <= h.maxZ + 1.0f) return false;
        }
    }
    for (const auto& p : world.openingPits) {
        if (p.active && fabsf(qz - p.z) < p.radius + 1.0f) return false;
    }
    return true;
}

bool Player::isRespawnClearOfHazards(const World& world, float qz) const {
    for (const auto& h : world.hazards) {
        if (!h.active || fabsf(h.baseY) > 3.0f) continue;
        if (h.type == HAZ_ROLLING_LOG && fabsf(qz - h.z) < 4.0f) return false;
        if ((h.type == HAZ_LOG || h.type == HAZ_FIRE || h.type == HAZ_SCORPION || h.type == HAZ_SNAKE) &&
            fabsf(qz - h.z) < 2.8f) return false;
    }
    return true;
}

bool Player::isTunnelRespawnClear(const World& world, float qz) const {
    for (const auto& h : world.hazards) {
        if (h.active && h.type == HAZ_SCORPION && fabsf(qz - h.z) < 4.0f) return false;
    }
    for (const auto& wl : world.tunnelWalls) {
        if (wl.active && fabsf(qz - wl.z) < 2.5f) return false;
    }
    return true;
}

float Player::findSafeTunnelRespawnZ(const World& world, float baseZ) const {
    static const float offs[7] = {0, -4, 4, -8, 8, -12, 12};
    for (float o : offs) {
        if (isTunnelRespawnClear(world, baseZ + o)) return baseZ + o;
    }
    return baseZ;
}

float Player::findSafeRespawnZ(const World& world, float baseZ, int screenIndex) const {
    float sStart = -screenIndex * SCREEN_LENGTH;
    float sEnd   = -(screenIndex + 1) * SCREEN_LENGTH;
    float minZ = sEnd + 2.0f;
    float maxZ = sStart + 10.0f;
    static const float offs[11] = {0, -4, 4, -8, 8, -12, 12, -16, 16, -20, 20};
    for (float o : offs) {
        float c = clampf(baseZ + o, minZ, maxZ);
        if (isRespawnGroundSafe(world, c) && isRespawnClearOfHazards(world, c)) return c;
    }
    return clampf(baseZ, minZ, maxZ);
}

void Player::respawn(World& world) {
    isDying = false;
    vy = 0.0f;
    vz = 0.0f;
    isGrounded = false;
    isTripped = false;
    trippingHazardIdx = -1;
    tripStandTimer = 0.0f;
    tripCooldown = 0.0f;

    bool tunnelRespawn = (deathReason == DEATH_SCORPION && diedInTunnel);
    diedInTunnel = false;
    inTunnel = tunnelRespawn;
    climbing = 0;
    climbGrace = 0.0f;
    crocBiteGraceTimer = 0.0f;
    warpActive = false;
    fov = BASE_FOV;

    if (!tunnelRespawn) world.deactivateTunnelCorridor();

    if (tunnelRespawn) {
        z = findSafeTunnelRespawnZ(world, z);
        y = TUNNEL_FLOOR_Y;
        isGrounded = true;
        respawnDrop = false;
    } else {
        float baseZ = hasCheckpoint ? checkpointZ : (-(int)floorf(-z / SCREEN_LENGTH) * SCREEN_LENGTH + 6.0f);
        int si = (int)floorf(-baseZ / SCREEN_LENGTH);
        z = findSafeRespawnZ(world, baseZ, si);
        y = RESPAWN_DROP_HEIGHT;
        isGrounded = false;
        respawnDrop = true;
    }

    camRotY = targetRotY;
    camY = y + EYE_HEIGHT;
}
