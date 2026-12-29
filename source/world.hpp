#pragma once
#include <cstdint>
#include "types.hpp"
#include "map_data.hpp"
#include "models.hpp"

// Fixed-capacity pools -> ZERO heap/linear allocations inside aptMainLoop()
constexpr int MAX_TREES_PER_SCREEN = 28;
constexpr int MAX_VINES            = 12;
constexpr int MAX_CROCS            = 24;
constexpr int MAX_ROLLING_LOGS     = 24;
constexpr int MAX_TREASURES        = 12;
constexpr int MAX_HAZARDS          = 96;
constexpr int MAX_CAMPFIRES        = 12;
constexpr int MAX_SNAKES           = 12;
constexpr int MAX_OPENING_PITS     = 12;
constexpr int MAX_TUNNEL_WALLS     = 4;
constexpr int MAX_DEBRIS           = 64;

enum HazardType : uint8_t {
    HAZ_NONE = 0,
    HAZ_LOG,
    HAZ_ROLLING_LOG,
    HAZ_LOG_EXIT_PIT,
    HAZ_LADDER_SHAFT,
    HAZ_TARPIT,
    HAZ_WATER,
    HAZ_DISAPPEARING_QUICKSAND,
    HAZ_FIRE,
    HAZ_SNAKE,
    HAZ_SCORPION
};

enum TreasureKind : uint8_t {
    TR_MONEY = 0,
    TR_SILVER,
    TR_GOLD,
    TR_DIAMOND
};

struct TreeInstance {
    float x, z, rotY;
};

struct ScreenSlot {
    bool active = false;
    int index = 0;
    float startZ = 0.0f;
    float endZ = 0.0f;
    ScreenType type = SCR_LOGS;
    GroundCutout groundCutout = GCUT_NONE;
    bool hasLogExitPit = false;
    uint8_t treeCount = 0;
    TreeInstance trees[MAX_TREES_PER_SCREEN];
    // Ceiling segments (up to 4 segments when HOLE_TRIPLE cuts 3 shafts)
    uint8_t ceilSegCount = 0;
    float ceilMinZ[4];
    float ceilMaxZ[4];
    float torchSeed[2];
};

struct ActiveVine {
    bool active = false;
    int screenIndex = 0;
    float centerZ = 0.0f;
    float time = 0.0f;
    float angle = 0.0f;
    float speed = 1.8f;
    float maxAngle = 0.85f;
    float length = 24.0f * 0.28f; // 6.72m
    float pivotY = 9.0f;

    void getTipWorld(float& outY, float& outZ) const {
        outY = pivotY - length * cosf(angle);
        outZ = centerZ - length * sinf(angle);
    }
};

struct ActiveCroc {
    bool active = false;
    int screenIndex = 0;
    float z = 0.0f;
    float mouthTimer = 0.0f;
    float currentAngle = 0.0f;
    bool isOpen = false;
    bool wasOpen = false;
    uint32_t eyeColor = 0xf8d820;
};

struct ActiveRollingLog {
    bool active = false;
    int screenIndex = 0;
    float z = 0.0f;
    float spawnZ = 0.0f;
    float y = 12.0f;
    float spawnY = 12.0f;
    float vy = 0.0f;
    float rotX = 0.0f;
    bool waiting = true;
    bool falling = false;
    bool fallingIntoPit = false;
    float clock = 0.0f;
    float nextDrop = 0.0f;
    float groundY = 0.45f;
    float exitPitZ = 0.0f;
    float speed = 9.0f;
    float knockTimer = 0.0f;
    float bandWidth = 0.01f;
    float bandOpacity = 0.8f;
    bool showShadow = false;
    bool visible = false;
};

struct ActiveHazard {
    bool active = false;
    HazardType type = HAZ_NONE;
    int screenIndex = 0; // -1 for dynamic tunnel corridor scorpions
    float z = 0.0f;
    float minZ = 0.0f;
    float maxZ = 0.0f;
    float centerZ = 0.0f;
    float half = 0.0f;
    bool hasLadder = false;
    bool ladderVisible = false;
    float ladderZ = 0.0f;
    bool plugVisible = false;
    // Scorpion patrol fields
    float baseZ = 0.0f;
    float baseY = 0.08f;
    float patrolRange = 3.0f;
    float time = 0.0f;
    float rotY = 0.0f;
    float rotZ = 0.0f;
    float curY = 0.08f;
    // Back-ref for rolling log / quicksand
    int poolIdx = -1;
};

struct ActiveTreasure {
    bool active = false;
    int screenIndex = 0;
    float z = 0.0f;
    float y = 0.05f;
    float rotY = 0.0f;
    uint32_t points = 2000;
    TreasureKind kind = TR_GOLD;
    uint8_t slotBit = 0; // 0..31 bit in collectedTreasureMask
    bool collected = false;
};

struct ActiveCampfire {
    bool active = false;
    int screenIndex = 0;
    float z = 0.0f;
    float time = 0.0f;
    float coreScaleXZ = 1.0f;
    float coreScaleY = 1.0f;
    float flameScaleY[3] = {1,1,1};
    float flameRotX[3] = {0,0,0};
    float flameRotZ[3] = {0,0,0};
    float emberPos[8][3];
    float emberSpeed[8];
    float emberSeed[8];
};

struct ActiveSnake {
    bool active = false;
    int screenIndex = 0;
    float z = 0.0f;
    float rotY = 0.0f;
    float time = 0.0f;
    float tongueRotX = 0.0f;
    float tailRotY = 0.0f;
};

struct QsSegmentState {
    float openAmount = 0.0f;
    bool isOpen = false;
    float leftX = 0.0f;
    float rightX = 0.0f;
    float sinkY = 0.0f;
    bool visible = true;
};

struct ActiveOpeningPit {
    bool active = false;
    int screenIndex = 0;
    float z = 0.0f;
    float radius = 10.0f;
    float timer = 0.0f;
    bool isOpen = false;
    bool wasOpen = false;
    bool rumblePlayed = false;
    uint8_t phase = 0; // 0=closed, 1=opening, 2=open, 3=closing
    float closedDur = 1.6f;
    float openingDur = 0.9f;
    float openDur = 1.8f;
    float closingDur = 0.9f;
    QsSegmentState segs[ModelLibrary::QS_SEGMENTS];
};

struct ActiveTunnelWall {
    bool active = false;
    float z = 0.0f;
};

struct DebrisPiece {
    bool active = false;
    int screenIndex = 0;
    float x, y, z;
    float vx, vy, vz;
    float rx, ry;
    float rotX, rotY;
    float size;
    float life;
    uint32_t color;
};

struct LogThreat {
    bool active = false;
    float t = 999.0f;
    float logZ = 0.0f;
    int screenIndex = 0;
};

struct TunnelCorridor {
    bool active = false;
    int entryScreenIndex = 0;
    int exitScreenIndex = 0;
    int screenDelta = 0;
    float entryZ = 0.0f;
    float exitZ = 0.0f;
    int direction = 1;
    // Bitset of rooms 1..255 (256 bits = 32 bytes)
    uint8_t interestingRooms[32];

    bool isRoomInteresting(int room) const {
        if (room < 1 || room > 255) return false;
        return (interestingRooms[room >> 3] & (1u << (room & 7))) != 0;
    }
    void setRoomInteresting(int room) {
        if (room < 1 || room > 255) return;
        interestingRooms[room >> 3] |= (uint8_t)(1u << (room & 7));
    }
};

struct World {
    ScreenSlot screens[MAX_ACTIVE_SCREENS];
    ActiveVine vines[MAX_VINES];
    ActiveCroc crocs[MAX_CROCS];
    ActiveRollingLog rollingLogs[MAX_ROLLING_LOGS];
    ActiveHazard hazards[MAX_HAZARDS];
    ActiveTreasure treasures[MAX_TREASURES];
    ActiveCampfire campfires[MAX_CAMPFIRES];
    ActiveSnake snakes[MAX_SNAKES];
    ActiveOpeningPit openingPits[MAX_OPENING_PITS];
    ActiveTunnelWall tunnelWalls[MAX_TUNNEL_WALLS];
    DebrisPiece debris[MAX_DEBRIS];

    TunnelCorridor corridor;
    LogThreat nearestLogThreat;
    uint32_t collectedTreasureMask = 0;
    float torchTime = 0.0f;
    uint32_t rngState = 0x13579BDFu;

    // QS segment bounds copied from ModelLibrary once
    float qsSegMinOff[ModelLibrary::QS_SEGMENTS];
    float qsSegMaxOff[ModelLibrary::QS_SEGMENTS];

    void init(const ModelLibrary& models);
    void fullReset();
    void updateVisibleScreens(int currentScreenIndex);
    void update(float delta, float playerZ, bool inTunnel, bool isClimbing, bool northFacing, float playerVz);

    void activateTunnelCorridor(int entryScreenIndex);
    void deactivateTunnelCorridor();

    bool isQuicksandOpenAt(const ActiveOpeningPit& pit, float z) const;
    float getWallZ(int screenIndex, int8_t wall) const;
    void claimTreasure(ActiveTreasure& tr);

    float rand01();

private:
    bool hasScreen(int screenIndex) const;
    void buildScreen(int index);
    void removeScreen(int slotIdx);
    void buildScreenFeatures(ScreenSlot& sc, float startZ, float endZ, float midZ, bool& outHasLogExit);
    void addStationaryLog(int screenIndex, float z);
    void addRollingLog(int screenIndex, float startZ, float endZ, int idx, int count);
    void addLogExitPit(int screenIndex, float startZ);
    void addLadderShaft(int screenIndex, float centerZ, float half, bool hasLadder);
    void addTarPit(int screenIndex, float centerZ, float length);
    void addWaterPond(int screenIndex, float centerZ, float length);
    void addOpeningQuicksand(int screenIndex, float z);
    void addCrocTrio(int screenIndex, float centerZ);
    void addVine(int screenIndex, float centerZ);
    void addSnake(int screenIndex, float z);
    void addCampfire(int screenIndex, float z);
    void addScorpion(int screenIndex, float z, float groundY, float patrolRange);
    void addTreasure(int screenIndex, float z, TreasureKind kind, uint8_t slotBit);
    void spawnLogShatter(int screenIndex, float z);
};
