#include "world.hpp"
#include "audio.hpp"
#include <cstring>
#include <cmath>

extern AudioSystem g_audio;

float World::rand01() {
    uint32_t x = rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState = x;
    return (x & 0xFFFFFF) / (float)0x1000000;
}

void World::init(const ModelLibrary& models) {
    for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) {
        qsSegMinOff[s] = models.qsSegMinOff[s];
        qsSegMaxOff[s] = models.qsSegMaxOff[s];
    }
    fullReset();
}

void World::fullReset() {
    deactivateTunnelCorridor();
    for (auto& x : screens)     x = {};
    for (auto& x : vines)       x = {};
    for (auto& x : crocs)       x = {};
    for (auto& x : rollingLogs) x = {};
    for (auto& x : hazards)     x = {};
    for (auto& x : treasures)   x = {};
    for (auto& x : campfires)   x = {};
    for (auto& x : snakes)      x = {};
    for (auto& x : openingPits) x = {};
    for (auto& x : tunnelWalls) x = {};
    for (auto& x : debris)      x = {};
    corridor = {};
    nearestLogThreat = {};
    collectedTreasureMask = 0;
    torchTime = 0.0f;
    rngState = 0x13579BDFu;

    // Build initial visible screens around screen 0
    for (int i = -1; i <= 2; i++) {
        buildScreen(i);
    }
}

bool World::hasScreen(int screenIndex) const {
    for (int i = 0; i < MAX_ACTIVE_SCREENS; i++) {
        if (screens[i].active && screens[i].index == screenIndex) return true;
    }
    return false;
}

void World::removeScreen(int slotIdx) {
    int idx = screens[slotIdx].index;
    screens[slotIdx].active = false;
    for (auto& v : vines) if (v.active && v.screenIndex == idx) v.active = false;
    for (auto& c : crocs) if (c.active && c.screenIndex == idx) c.active = false;
    for (auto& l : rollingLogs) if (l.active && l.screenIndex == idx) l.active = false;
    for (auto& h : hazards) if (h.active && h.screenIndex == idx) h.active = false;
    for (auto& t : treasures) if (t.active && t.screenIndex == idx) t.active = false;
    for (auto& f : campfires) if (f.active && f.screenIndex == idx) f.active = false;
    for (auto& s : snakes) if (s.active && s.screenIndex == idx) s.active = false;
    for (auto& p : openingPits) if (p.active && p.screenIndex == idx) p.active = false;
    for (auto& d : debris) if (d.active && d.screenIndex == idx) d.active = false;
}

void World::updateVisibleScreens(int currentScreenIndex) {
    // Evict out-of-range screens first to free slots
    for (int i = 0; i < MAX_ACTIVE_SCREENS; i++) {
        if (!screens[i].active) continue;
        int idx = screens[i].index;
        if (idx < currentScreenIndex - KEEP_SCREENS_BEHIND ||
            idx > currentScreenIndex + KEEP_SCREENS_AHEAD + 1) {
            removeScreen(i);
        }
    }
    // Build missing screens in [current - 1 .. current + 2]
    for (int i = currentScreenIndex - KEEP_SCREENS_BEHIND;
         i <= currentScreenIndex + KEEP_SCREENS_AHEAD; i++) {
        if (!hasScreen(i)) {
            buildScreen(i);
        }
    }
}

void World::buildScreen(int index) {
    int slot = -1;
    for (int i = 0; i < MAX_ACTIVE_SCREENS; i++) {
        if (!screens[i].active) { slot = i; break; }
    }
    if (slot < 0) return;

    ScreenSlot& sc = screens[slot];
    sc = {};
    sc.active = true;
    sc.index = index;
    sc.startZ = -index * SCREEN_LENGTH;
    sc.endZ   = -(index + 1) * SCREEN_LENGTH;
    float midZ = 0.5f * (sc.startZ + sc.endZ);
    sc.type = getScreenType(index);
    sc.torchSeed[0] = rand01() * 10.0f;
    sc.torchSeed[1] = rand01() * 10.0f;

    // Deterministic corridor trees (matches ScreenBuilder.js)
    sc.treeCount = 0;
    uint32_t savedRng = rngState;
    rngState = (uint32_t)(wrapPhase(index) + 1) * 2654435761u ^ 0xA5A5A5A5u;
    for (float z = sc.startZ; z > sc.endZ && sc.treeCount + 4 <= MAX_TREES_PER_SCREEN; z -= 10.0f) {
        float rot = ((int)fabsf(z) % 4) * 1.5707963f;
        sc.trees[sc.treeCount++] = {-5.8f - rand01() * 1.5f, z + (rand01() - 0.5f) * 2.0f, rot};
        sc.trees[sc.treeCount++] = {-10.5f - rand01() * 2.0f, z + 4.0f, rot + 1.5707963f};
        sc.trees[sc.treeCount++] = { 5.8f + rand01() * 1.5f, z + (rand01() - 0.5f) * 2.0f, rot + 3.1415926f};
        sc.trees[sc.treeCount++] = { 10.5f + rand01() * 2.0f, z + 4.0f, rot + 4.7123889f};
    }
    rngState = savedRng;

    // Ground cutout selection
    switch (sc.type) {
        case SCR_QUICKSAND_VINE:
        case SCR_TAR_PIT_VINE:
        case SCR_CROCODILE_VINE:
        case SCR_CROCODILE_POND:
        case SCR_QUICKSAND_VINE_OPEN:
        case SCR_BLUE_QUICKSAND:
        case SCR_DISAPPEARING_QUICKSAND:
            sc.groundCutout = GCUT_CENTRAL_PIT;
            break;
        case SCR_HOLE_SINGLE:
            sc.groundCutout = GCUT_HOLE_SINGLE;
            break;
        case SCR_HOLE_TRIPLE:
            sc.groundCutout = GCUT_HOLE_TRIPLE;
            break;
        default:
            sc.groundCutout = GCUT_NONE;
            break;
    }

    // Ceiling segments (cut openings at ladder shafts)
    struct Cut { float c0, c1; };
    Cut cuts[3];
    int nCuts = 0;
    if (sc.type == SCR_HOLE_SINGLE) {
        cuts[nCuts++] = {midZ - 1.5f, midZ + 1.5f};
    } else if (sc.type == SCR_HOLE_TRIPLE) {
        cuts[nCuts++] = {(midZ - 12.0f) - 1.5f, (midZ - 12.0f) + 1.5f};
        cuts[nCuts++] = {midZ - 1.5f, midZ + 1.5f};
        cuts[nCuts++] = {(midZ + 12.0f) - 1.5f, (midZ + 12.0f) + 1.5f};
    }
    float cur = sc.endZ;
    sc.ceilSegCount = 0;
    for (int i = 0; i < nCuts; i++) {
        float hi = minf(cuts[i].c0, sc.startZ);
        if (hi - cur >= 0.3f && sc.ceilSegCount < 4) {
            sc.ceilMinZ[sc.ceilSegCount] = cur;
            sc.ceilMaxZ[sc.ceilSegCount] = hi;
            sc.ceilSegCount++;
        }
        cur = maxf(cur, cuts[i].c1);
    }
    if (sc.startZ - cur >= 0.3f && sc.ceilSegCount < 4) {
        sc.ceilMinZ[sc.ceilSegCount] = cur;
        sc.ceilMaxZ[sc.ceilSegCount] = sc.startZ;
        sc.ceilSegCount++;
    }

    sc.hasLogExitPit = false;
    buildScreenFeatures(sc, sc.startZ, sc.endZ, midZ, sc.hasLogExitPit);
}

void World::buildScreenFeatures(ScreenSlot& sc, float startZ, float endZ, float midZ, bool& outHasLogExit) {
    const LfsrEntry& spec = getAuthenticSpec(sc.index);
    uint8_t obj = spec.objectType;
    uint8_t scene = spec.sceneType;
    float objZGround = startZ - SCREEN_LENGTH * (134.0f / 160.0f);
    static const TreasureKind kinds[4] = {TR_MONEY, TR_SILVER, TR_GOLD, TR_DIAMOND};

    auto addOverlay = [&]() {
        if (scene == 5) return;
        if (obj <= 3) {
            static const int counts[4] = {1, 2, 2, 3};
            int cnt = counts[obj];
            for (int i = 0; i < cnt; i++) addRollingLog(sc.index, startZ, endZ, i, cnt);
            addLogExitPit(sc.index, startZ);
            outHasLogExit = true;
        } else if (obj == 4) {
            addStationaryLog(sc.index, objZGround);
        } else if (obj == 5) {
            addStationaryLog(sc.index, objZGround + 5.0f);
            addStationaryLog(sc.index, objZGround - 5.0f);
        } else if (obj == 6) {
            addCampfire(sc.index, objZGround);
        } else if (obj == 7) {
            addSnake(sc.index, objZGround);
        }
    };

    switch (sc.type) {
        case SCR_HOLE_SINGLE:
            addLadderShaft(sc.index, midZ, 1.5f, true);
            addOverlay();
            break;
        case SCR_HOLE_TRIPLE:
            addLadderShaft(sc.index, midZ + 12.0f, 1.5f, false);
            addLadderShaft(sc.index, midZ, 1.5f, true);
            addLadderShaft(sc.index, midZ - 12.0f, 1.5f, false);
            addOverlay();
            break;
        case SCR_DISAPPEARING_QUICKSAND: {
            addOpeningQuicksand(sc.index, midZ);
            uint8_t slotBit = spec.treasureSlot & 31u;
            if ((collectedTreasureMask & (1u << slotBit)) == 0) {
                addTreasure(sc.index, objZGround, kinds[obj & 3], slotBit);
            }
            break;
        }
        case SCR_BLUE_QUICKSAND:
            addOpeningQuicksand(sc.index, midZ);
            addOverlay();
            break;
        case SCR_QUICKSAND_VINE:
            addWaterPond(sc.index, midZ, 20.0f);
            addVine(sc.index, midZ);
            addOverlay();
            break;
        case SCR_TAR_PIT_VINE:
            addTarPit(sc.index, midZ, 20.0f);
            addVine(sc.index, midZ);
            addOverlay();
            break;
        case SCR_CROCODILE_VINE:
            addWaterPond(sc.index, midZ, 20.0f);
            addCrocTrio(sc.index, midZ);
            addVine(sc.index, midZ);
            break;
        case SCR_CROCODILE_POND:
            addWaterPond(sc.index, midZ, 20.0f);
            addCrocTrio(sc.index, midZ);
            break;
        case SCR_QUICKSAND_VINE_OPEN:
            addOpeningQuicksand(sc.index, midZ);
            addVine(sc.index, midZ);
            addOverlay();
            break;
        default:
            addStationaryLog(sc.index, midZ);
            break;
    }
}

static int findFreeHazard(ActiveHazard* arr, int max) {
    for (int i = 0; i < max; i++) if (!arr[i].active) return i;
    return -1;
}

void World::addStationaryLog(int screenIndex, float z) {
    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi < 0) return;
    ActiveHazard& h = hazards[hi];
    h = {};
    h.active = true;
    h.type = HAZ_LOG;
    h.screenIndex = screenIndex;
    h.z = z;
    h.baseY = 0.45f;
}

void World::addRollingLog(int screenIndex, float startZ, float endZ, int idx, int count) {
    int li = -1;
    for (int i = 0; i < MAX_ROLLING_LOGS; i++) if (!rollingLogs[i].active) { li = i; break; }
    if (li < 0) return;
    ActiveRollingLog& l = rollingLogs[li];
    l = {};
    l.active = true;
    l.screenIndex = screenIndex;
    l.spawnZ = endZ + 8.0f;
    l.z = l.spawnZ;
    l.spawnY = 12.0f;
    l.y = l.spawnY;
    l.waiting = true;
    l.nextDrop = (idx * ROLLING_CYCLE) / (float)count;
    l.exitPitZ = startZ - 2.25f;
    l.speed = 9.0f;
    l.visible = false;
    l.showShadow = false;

    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi >= 0) {
        ActiveHazard& h = hazards[hi];
        h = {};
        h.active = true;
        h.type = HAZ_ROLLING_LOG;
        h.screenIndex = screenIndex;
        h.z = l.z;
        h.baseY = 0.45f;
        h.poolIdx = li;
    }
}

void World::addLogExitPit(int screenIndex, float startZ) {
    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi < 0) return;
    float centerZ = startZ - 2.25f;
    ActiveHazard& h = hazards[hi];
    h = {};
    h.active = true;
    h.type = HAZ_LOG_EXIT_PIT;
    h.screenIndex = screenIndex;
    h.centerZ = centerZ;
    h.minZ = centerZ - 0.75f;
    h.maxZ = centerZ + 0.75f;
}

void World::addLadderShaft(int screenIndex, float centerZ, float half, bool hasLadder) {
    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi < 0) return;
    ActiveHazard& h = hazards[hi];
    h = {};
    h.active = true;
    h.type = HAZ_LADDER_SHAFT;
    h.screenIndex = screenIndex;
    h.centerZ = centerZ;
    h.half = half;
    h.minZ = centerZ - half;
    h.maxZ = centerZ + half;
    h.hasLadder = hasLadder;
    bool openShaft = corridor.active && (corridor.entryScreenIndex == screenIndex || corridor.exitScreenIndex == screenIndex);
    h.ladderVisible = hasLadder && openShaft;
    h.ladderZ = centerZ - half + 0.45f;
    h.plugVisible = hasLadder && !openShaft;
}

void World::addTarPit(int screenIndex, float centerZ, float length) {
    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi < 0) return;
    ActiveHazard& h = hazards[hi];
    h = {};
    h.active = true;
    h.type = HAZ_TARPIT;
    h.screenIndex = screenIndex;
    h.centerZ = centerZ;
    h.minZ = centerZ - length * 0.5f;
    h.maxZ = centerZ + length * 0.5f;
}

void World::addWaterPond(int screenIndex, float centerZ, float length) {
    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi < 0) return;
    ActiveHazard& h = hazards[hi];
    h = {};
    h.active = true;
    h.type = HAZ_WATER;
    h.screenIndex = screenIndex;
    h.centerZ = centerZ;
    h.minZ = centerZ - length * 0.5f;
    h.maxZ = centerZ + length * 0.5f;
}

void World::addOpeningQuicksand(int screenIndex, float z) {
    int pi = -1;
    for (int i = 0; i < MAX_OPENING_PITS; i++) if (!openingPits[i].active) { pi = i; break; }
    if (pi < 0) return;
    ActiveOpeningPit& p = openingPits[pi];
    p = {};
    p.active = true;
    p.screenIndex = screenIndex;
    p.z = z;
    p.radius = 10.0f;
    p.timer = rand01() * 2.0f;
    for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) {
        p.segs[s].visible = true;
        p.segs[s].leftX = 0.0f;
        p.segs[s].rightX = 0.0f;
    }

    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi >= 0) {
        ActiveHazard& h = hazards[hi];
        h = {};
        h.active = true;
        h.type = HAZ_DISAPPEARING_QUICKSAND;
        h.screenIndex = screenIndex;
        h.z = z;
        h.centerZ = z;
        h.minZ = z - 10.0f;
        h.maxZ = z + 10.0f;
        h.poolIdx = pi;
    }
}

void World::addCrocTrio(int screenIndex, float centerZ) {
    static const float offsets[3] = {6.5f, 0.0f, -6.5f};
    for (int k = 0; k < 3; k++) {
        int ci = -1;
        for (int i = 0; i < MAX_CROCS; i++) if (!crocs[i].active) { ci = i; break; }
        if (ci < 0) return;
        ActiveCroc& c = crocs[ci];
        c = {};
        c.active = true;
        c.screenIndex = screenIndex;
        c.z = centerZ + offsets[k];
        c.mouthTimer = k * 1.1f;
        c.eyeColor = 0xf8d820;
    }
}

void World::addVine(int screenIndex, float centerZ) {
    int vi = -1;
    for (int i = 0; i < MAX_VINES; i++) if (!vines[i].active) { vi = i; break; }
    if (vi < 0) return;
    ActiveVine& v = vines[vi];
    v = {};
    v.active = true;
    v.screenIndex = screenIndex;
    v.centerZ = centerZ;
    v.time = rand01() * 3.1415926f;
    v.angle = sinf(v.time) * v.maxAngle;
}

void World::addSnake(int screenIndex, float z) {
    int si = -1;
    for (int i = 0; i < MAX_SNAKES; i++) if (!snakes[i].active) { si = i; break; }
    if (si < 0) return;
    ActiveSnake& s = snakes[si];
    s = {};
    s.active = true;
    s.screenIndex = screenIndex;
    s.z = z;
    s.rotY = (rand01() - 0.5f) * 0.4f;
    s.time = rand01() * 6.283185f;

    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi >= 0) {
        ActiveHazard& h = hazards[hi];
        h = {};
        h.active = true;
        h.type = HAZ_SNAKE;
        h.screenIndex = screenIndex;
        h.z = z;
        h.baseY = 0.0f;
    }
}

void World::addCampfire(int screenIndex, float z) {
    int fi = -1;
    for (int i = 0; i < MAX_CAMPFIRES; i++) if (!campfires[i].active) { fi = i; break; }
    if (fi < 0) return;
    ActiveCampfire& f = campfires[fi];
    f = {};
    f.active = true;
    f.screenIndex = screenIndex;
    f.z = z;
    f.time = rand01() * 10.0f;
    for (int k = 0; k < 8; k++) {
        f.emberPos[k][0] = (rand01() - 0.5f) * 0.7f;
        f.emberPos[k][1] = 0.4f + rand01() * 1.6f;
        f.emberPos[k][2] = (rand01() - 0.5f) * 0.7f;
        f.emberSpeed[k] = 1.0f + rand01() * 1.4f;
        f.emberSeed[k] = rand01() * 6.283185f;
    }

    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi >= 0) {
        ActiveHazard& h = hazards[hi];
        h = {};
        h.active = true;
        h.type = HAZ_FIRE;
        h.screenIndex = screenIndex;
        h.z = z;
        h.baseY = 0.0f;
    }
}

void World::addScorpion(int screenIndex, float z, float groundY, float patrolRange) {
    int hi = findFreeHazard(hazards, MAX_HAZARDS);
    if (hi < 0) return;
    ActiveHazard& h = hazards[hi];
    h = {};
    h.active = true;
    h.type = HAZ_SCORPION;
    h.screenIndex = screenIndex;
    h.baseZ = z;
    h.z = z;
    h.baseY = groundY;
    h.curY = groundY;
    h.patrolRange = patrolRange;
    h.time = 0.0f;
}

void World::addTreasure(int screenIndex, float z, TreasureKind kind, uint8_t slotBit) {
    int ti = -1;
    for (int i = 0; i < MAX_TREASURES; i++) if (!treasures[i].active) { ti = i; break; }
    if (ti < 0) return;
    ActiveTreasure& t = treasures[ti];
    t = {};
    t.active = true;
    t.screenIndex = screenIndex;
    t.z = z;
    t.kind = kind;
    t.slotBit = slotBit;
    t.y = (kind == TR_DIAMOND) ? 0.30f : 0.05f;
    switch (kind) {
        case TR_MONEY:   t.points = 2000; break;
        case TR_SILVER:  t.points = 3000; break;
        case TR_GOLD:    t.points = 4000; break;
        case TR_DIAMOND: t.points = 5000; break;
    }
}

void World::claimTreasure(ActiveTreasure& tr) {
    tr.collected = true;
    collectedTreasureMask |= (1u << (tr.slotBit & 31u));
}

bool World::isQuicksandOpenAt(const ActiveOpeningPit& pit, float z) const {
    float rel = z - pit.z;
    if (fabsf(rel) >= pit.radius) return false;
    for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) {
        if (rel <= qsSegMaxOff[s] && rel >= qsSegMinOff[s]) {
            return pit.segs[s].isOpen;
        }
    }
    return pit.isOpen;
}

float World::getWallZ(int screenIndex, int8_t wall) const {
    float startZ = -screenIndex * SCREEN_LENGTH;
    return (wall == 1) ? (startZ - SCREEN_LENGTH) : startZ;
}

void World::activateTunnelCorridor(int entryScreenIndex) {
    deactivateTunnelCorridor();

    const ShortcutEntry* sc = getShortcut(entryScreenIndex);
    if (!sc || sc->count < 2) return;

    const SurfaceMapEntry& entryMap = getSurfaceMap(entryScreenIndex);
    if (entryMap.hole == 0) return;

    int exitPhase = sc->rooms[sc->count - 1] - 1;
    int direction = (entryMap.wall == 1) ? 1 : -1;
    int roomCount = (direction > 0)
        ? (wrapPhase(entryScreenIndex) - exitPhase + 255) % 255
        : (exitPhase - wrapPhase(entryScreenIndex) + 255) % 255;
    int screenDelta = (direction > 0) ? -roomCount : roomCount;
    int exitScreenIndex = entryScreenIndex + screenDelta;

    const SurfaceMapEntry& exitMap = getSurfaceMap(exitScreenIndex);
    float nearWallZ = getWallZ(entryScreenIndex, entryMap.wall);
    float farWallZ  = getWallZ(exitScreenIndex, exitMap.wall);

    tunnelWalls[0] = {true, nearWallZ};
    tunnelWalls[1] = {true, farWallZ};

    // Build interesting room bitset & spawn scorpions in intermediate rooms
    corridor = {};
    corridor.active = true;
    corridor.entryScreenIndex = entryScreenIndex;
    corridor.exitScreenIndex = exitScreenIndex;
    corridor.screenDelta = screenDelta;
    corridor.entryZ = -entryScreenIndex * SCREEN_LENGTH - SCREEN_LENGTH * 0.5f;
    corridor.exitZ  = -exitScreenIndex * SCREEN_LENGTH - SCREEN_LENGTH * 0.5f;
    corridor.direction = direction;

    for (int i = 0; i < sc->count; i++) {
        corridor.setRoomInteresting(sc->rooms[i]);
    }

    int totalScreens = abs(screenDelta);
    int step = (screenDelta >= 0) ? 1 : -1;
    for (int k = 1; k < totalScreens; k++) {
        int s = entryScreenIndex + step * k;
        int rm = screenRoom(s);
        bool isScorpRoom = false;
        for (int i = 1; i + 1 < sc->count; i++) {
            if (sc->rooms[i] == rm) { isScorpRoom = true; break; }
        }
        if (isScorpRoom) {
            float scZ = -s * SCREEN_LENGTH - SCREEN_LENGTH * 0.5f;
            addScorpion(-1, scZ, TUNNEL_FLOOR_Y + 0.08f, SCREEN_LENGTH * 0.25f);
        }
    }

    // Open ceiling plugs & show ladders for entry and exit screens
    for (auto& h : hazards) {
        if (!h.active || h.type != HAZ_LADDER_SHAFT || !h.hasLadder) continue;
        bool isOpen = (h.screenIndex == entryScreenIndex || h.screenIndex == exitScreenIndex);
        h.plugVisible = !isOpen;
        h.ladderVisible = isOpen;
    }
}

void World::deactivateTunnelCorridor() {
    if (!corridor.active) return;
    for (auto& w : tunnelWalls) w.active = false;
    for (auto& h : hazards) {
        if (h.active && h.type == HAZ_SCORPION && h.screenIndex == -1) h.active = false;
        if (h.active && h.type == HAZ_LADDER_SHAFT && h.hasLadder) {
            h.plugVisible = true;
            h.ladderVisible = false;
        }
    }
    corridor = {};
}

void World::spawnLogShatter(int screenIndex, float z) {
    static const uint32_t cols[3] = {0x784414, 0x542d0a, 0x9a5c20};
    int spawned = 0;
    for (int i = 0; i < MAX_DEBRIS && spawned < 16; i++) {
        if (debris[i].active) continue;
        DebrisPiece& d = debris[i];
        d.active = true;
        d.screenIndex = screenIndex;
        d.size = 0.22f + rand01() * 0.28f;
        d.x = (rand01() - 0.5f) * 6.4f;
        d.y = 0.2f + rand01() * 0.5f;
        d.z = z + (rand01() - 0.5f) * 1.2f;
        d.vx = (rand01() - 0.5f) * 8.0f;
        d.vy = 2.5f + rand01() * 4.5f;
        d.vz = (rand01() - 0.5f) * 6.0f;
        d.rx = (rand01() - 0.5f) * 12.0f;
        d.ry = (rand01() - 0.5f) * 12.0f;
        d.rotX = rand01() * 3.0f;
        d.rotY = rand01() * 3.0f;
        d.life = 0.7f + rand01() * 0.4f;
        d.color = cols[spawned % 3];
        spawned++;
    }
}

void World::update(float delta, float playerZ, bool inTunnel, bool isClimbing, bool northFacing, float playerVz) {
    (void)inTunnel;
    (void)isClimbing;
    int currentScreen = (int)floorf(-playerZ / SCREEN_LENGTH);
    float ladderSide = northFacing ? -1.0f : 1.0f;
    float facingDir  = northFacing ? -1.0f : 1.0f;

    auto isAhead = [&](float hz) { return (hz - playerZ) * facingDir > -2.0f; };

    // Ladder wall tracking & visibility
    for (auto& h : hazards) {
        if (!h.active || h.type != HAZ_LADDER_SHAFT || !h.hasLadder) continue;
        h.ladderZ = h.centerZ + ladderSide * (h.half - 0.45f);
        h.ladderVisible = corridor.active &&
            (h.screenIndex == corridor.entryScreenIndex || h.screenIndex == corridor.exitScreenIndex);
    }

    // 1. Vines
    for (auto& v : vines) {
        if (!v.active) continue;
        if (fabsf(v.centerZ - playerZ) > 90.0f) continue;
        v.time += delta * v.speed;
        v.angle = sinf(v.time) * v.maxAngle;
    }

    // 2. Crocodiles
    for (auto& c : crocs) {
        if (!c.active) continue;
        c.mouthTimer += delta;
        float ct = fmodf(c.mouthTimer, 4.4f);
        float targetAngle = 0.0f;
        uint32_t eye = 0xf8d820;
        if (ct < 2.5f) {
            c.isOpen = false;
            targetAngle = 0.0f;
            eye = 0xf8d820;
            if (c.wasOpen) {
                if (isAhead(c.z)) g_audio.playCrocSnap();
                c.wasOpen = false;
            }
        } else if (ct < 2.8f) {
            c.isOpen = false;
            targetAngle = -0.2f;
            eye = 0xff8800;
        } else if (ct < 4.1f) {
            c.isOpen = true;
            c.wasOpen = true;
            targetAngle = -1.15f;
            eye = 0xff0000;
        } else {
            c.isOpen = true;
            targetAngle = 0.0f;
            eye = 0xff0000;
        }
        if (fabsf(c.z - playerZ) > 90.0f) continue;
        c.eyeColor = eye;
        c.currentAngle = lerpf(c.currentAngle, targetAngle, minf(1.0f, delta * 16.0f));
    }

    // 3. Rolling logs
    nearestLogThreat = {};
    for (int i = 0; i < MAX_ROLLING_LOGS; i++) {
        ActiveRollingLog& l = rollingLogs[i];
        if (!l.active) continue;
        l.clock += delta;
        if (l.waiting) {
            if (l.clock >= l.nextDrop) {
                l.nextDrop += ROLLING_CYCLE;
                l.waiting = false;
                l.falling = true;
                l.z = l.spawnZ;
                l.y = l.spawnY;
                l.vy = 0.0f;
                l.visible = true;
                l.showShadow = true;
            } else {
                continue;
            }
        }

        bool near = fabsf(l.z - playerZ) < 40.0f;
        if (l.falling) {
            l.vy -= 30.0f * delta;
            l.y += l.vy * delta;
            if (near) {
                float progress = clampf(1.0f - (l.y - l.groundY) / (l.spawnY - l.groundY), 0.0f, 1.0f);
                l.bandWidth = maxf(0.01f, progress * 9.5f);
                l.bandOpacity = 0.4f + progress * 0.5f;
                l.showShadow = true;
            }
            if (l.y <= l.groundY) {
                l.y = l.groundY;
                l.vy = 0.0f;
                l.falling = false;
                l.showShadow = false;
            }
            l.rotX += delta * 3.0f;
        } else if (l.fallingIntoPit) {
            l.vy -= 30.0f * delta;
            l.y += l.vy * delta;
            l.z = l.exitPitZ;
            l.rotX += delta * 10.0f;
            if (l.y <= 0.2f) {
                spawnLogShatter(l.screenIndex, l.z);
                l.waiting = true;
                l.falling = false;
                l.fallingIntoPit = false;
                l.visible = false;
                l.showShadow = false;
            }
        } else {
            l.y = l.groundY;
            l.rotX += delta * 12.0f;
            l.z += l.speed * delta;
            if (near) {
                float ldz = fabsf(l.z - playerZ);
                if (ldz < 25.0f) {
                    l.knockTimer -= delta;
                    if (l.knockTimer <= 0.0f) {
                        g_audio.playWoodKnock(0.06f + 0.30f * (1.0f - ldz / 25.0f));
                        l.knockTimer = 0.12f + (ldz / 25.0f) * 0.7f;
                    }
                }
            }
            if (l.screenIndex == currentScreen) {
                float relV = playerVz - l.speed;
                float tHit = 999.0f;
                if (fabsf(relV) > 0.5f) tHit = (l.z - playerZ) / relV;
                if (tHit >= 0.0f && tHit < 4.0f && (!nearestLogThreat.active || tHit < nearestLogThreat.t)) {
                    nearestLogThreat = {true, tHit, l.z, l.screenIndex};
                }
            }
            if (l.z >= l.exitPitZ) {
                l.z = l.exitPitZ;
                l.y = l.groundY;
                l.vy = 0.0f;
                l.fallingIntoPit = true;
                l.showShadow = false;
            }
        }
    }
    // Sync rolling log hazard Z
    for (auto& h : hazards) {
        if (h.active && h.type == HAZ_ROLLING_LOG && h.poolIdx >= 0) {
            h.z = rollingLogs[h.poolIdx].z;
        }
    }

    // 4. Debris
    for (auto& d : debris) {
        if (!d.active) continue;
        d.life -= delta;
        if (d.life <= 0.0f) { d.active = false; continue; }
        d.vy -= 22.0f * delta;
        d.x += d.vx * delta;
        d.y += d.vy * delta;
        d.z += d.vz * delta;
        float floorY = d.size * 0.5f;
        if (d.y < floorY) {
            d.y = floorY;
            d.vy *= -0.35f;
            d.vx *= 0.6f;
            d.vz *= 0.6f;
            d.rx *= 0.6f;
            d.ry *= 0.6f;
        }
        d.rotX += d.rx * delta;
        d.rotY += d.ry * delta;
    }

    // 5. Opening quicksand
    for (auto& pit : openingPits) {
        if (!pit.active) continue;
        pit.timer += delta;
        const int n = ModelLibrary::QS_SEGMENTS;
        float total = pit.closedDur + pit.openingDur + pit.openDur + pit.closingDur;
        float ct = fmodf(pit.timer, total);
        uint8_t phase = 0;
        if (ct < pit.closedDur) phase = 0;
        else if (ct < pit.closedDur + pit.openingDur) phase = 1;
        else if (ct < pit.closedDur + pit.openingDur + pit.openDur) phase = 2;
        else phase = 3;
        pit.phase = phase;

        if (phase == 1 && !pit.rumblePlayed && isAhead(pit.z)) {
            g_audio.playQuicksandRumble();
            pit.rumblePlayed = true;
        } else if (phase == 0 && pit.wasOpen) {
            if (isAhead(pit.z)) g_audio.playGroundThud();
            pit.wasOpen = false;
            pit.rumblePlayed = false;
        }

        bool far = fabsf(pit.z - playerZ) > 90.0f;
        int openCount = 0;
        float half = maxf(0.5f, (n - 1) * 0.5f);
        for (int i = 0; i < n; i++) {
            float d = fabsf(i - (n - 1) * 0.5f) / half;
            float openStart  = pit.closedDur + d * pit.openingDur;
            float closeStart = pit.closedDur + pit.openingDur + pit.openDur + (1.0f - d) * pit.closingDur;
            float target = (ct >= openStart && ct < closeStart) ? 1.0f : 0.0f;
            auto& seg = pit.segs[i];
            seg.openAmount = lerpf(seg.openAmount, target, minf(1.0f, delta * 10.0f));
            if (fabsf(seg.openAmount - target) < 0.01f) seg.openAmount = target;
            seg.isOpen = seg.openAmount > 0.5f;
            if (seg.isOpen) openCount++;
            if (far) continue;
            float sep = seg.openAmount * 1.4f;
            float sink = seg.openAmount * 4.0f;
            float moving = (seg.openAmount > 0.03f && fabsf(target - seg.openAmount) > 0.02f) ? 1.0f : 0.0f;
            float jitter = moving * sinf(pit.timer * 50.0f + i * 2.1f) * 0.06f;
            seg.leftX  = -sep + jitter;
            seg.rightX =  sep + jitter;
            seg.sinkY  = -sink;
            seg.visible = (seg.openAmount <= 0.95f);
        }
        pit.isOpen = (openCount > 0);
        if (openCount > 0) pit.wasOpen = true;
    }

    // 6. Ambient (torches, snakes, campfires, scorpions, treasures)
    torchTime += delta;
    for (auto& s : snakes) {
        if (!s.active) continue;
        s.time += delta;
        if (fabsf(s.z - playerZ) > 90.0f) continue;
        s.tongueRotX = (sinf(s.time * 5.0f) > 0.4f) ? sinf(s.time * 30.0f) * 0.4f : 0.0f;
        s.tailRotY = sinf(s.time * 8.0f) * 0.4f;
    }
    for (auto& f : campfires) {
        if (!f.active) continue;
        f.time += delta;
        if (fabsf(f.z - playerZ) > 90.0f) continue;
        float t = f.time;
        f.coreScaleY  = 1.0f + sinf(t * 14.0f) * 0.16f + cosf(t * 22.0f) * 0.10f;
        f.coreScaleXZ = 1.0f + sinf(t * 9.0f)  * 0.08f;
        for (int k = 0; k < 3; k++) {
            f.flameScaleY[k] = 1.0f + sinf(t * 12.0f + k * 1.7f) * 0.28f + sinf(t * 19.0f + k * 2.3f) * 0.14f;
            f.flameRotZ[k]   = sinf(t * 7.0f + k * 1.4f) * 0.08f;
            f.flameRotX[k]   = cosf(t * 8.0f + k * 1.8f) * 0.08f;
        }
        for (int k = 0; k < 8; k++) {
            f.emberPos[k][1] += f.emberSpeed[k] * delta;
            f.emberPos[k][0] += sinf(t * 5.0f + f.emberSeed[k]) * 0.012f;
            f.emberPos[k][2] += cosf(t * 4.0f + f.emberSeed[k]) * 0.012f;
            if (f.emberPos[k][1] > 2.5f) {
                f.emberPos[k][1] = 0.35f + rand01() * 0.2f;
                f.emberPos[k][0] = (rand01() - 0.5f) * 0.6f;
                f.emberPos[k][2] = (rand01() - 0.5f) * 0.6f;
            }
        }
    }
    for (auto& h : hazards) {
        if (!h.active || h.type != HAZ_SCORPION) continue;
        float pr = h.patrolRange > 0.1f ? h.patrolRange : 3.0f;
        h.time += delta * (2.2f / pr);
        if (fabsf(h.baseZ - playerZ) > 90.0f) continue;
        h.z = h.baseZ + sinf(h.time) * pr;
        h.rotY = (cosf(h.time) >= 0.0f) ? 0.0f : 3.1415926f;
        h.rotZ = sinf(h.time * 12.0f) * 0.04f;
        h.curY = h.baseY + fabsf(sinf(h.time * 12.0f)) * 0.03f;
    }
    for (auto& tr : treasures) {
        if (!tr.active || tr.collected) continue;
        if (fabsf(tr.z - playerZ) <= 90.0f) tr.rotY += delta * 2.2f;
    }
}
