#pragma once
#include "voxel_mesh.hpp"

// Cutout variants for pre-baked ground VBOs (zero runtime allocation)
enum GroundCutout : uint8_t {
    GCUT_NONE = 0,          // Solid trail (LOGS)
    GCUT_CENTRAL_PIT = 1,   // 20m center cutout (water/tar/quicksand)
    GCUT_HOLE_SINGLE = 2,   // Center ladder shaft (half=2.0)
    GCUT_HOLE_TRIPLE = 3,   // 3 ladder shafts (midZ+12, midZ, midZ-12, half=1.5)
    GCUT_COUNT = 4
};

struct ModelLibrary {
    // Primitives
    VboMesh unitBox;
    VboMesh unitPlane;
    VboMesh unitCone;

    // Ground variants: [cutout][hasLogExitPit]
    VboMesh ground[GCUT_COUNT][2];

    // Environment & Props
    VboMesh tree;
    VboMesh log;
    VboMesh vine;
    VboMesh brickWallMortar;
    VboMesh brickWallBricks;

    // Crocodile
    VboMesh crocBase;
    VboMesh crocUpperJaw;

    // Campfire
    VboMesh fireBase;
    VboMesh fireCore;
    VboMesh fireMain;
    VboMesh fireSide1;
    VboMesh fireSide2;

    // Enemies
    VboMesh scorpion;
    VboMesh snakeBody;
    VboMesh snakeTongue;
    VboMesh snakeTail;

    // Treasures
    VboMesh treasureMoney;
    VboMesh treasureSilver;
    VboMesh treasureGold;
    VboMesh treasureDiamond;

    // Opening Quicksand
    static constexpr int QS_SEGMENTS = 12;
    VboMesh qsPitWalls;
    VboMesh qsSegL[QS_SEGMENTS];
    VboMesh qsSegR[QS_SEGMENTS];
    float qsSegMinOff[QS_SEGMENTS];
    float qsSegMaxOff[QS_SEGMENTS];
    float qsBaseOffset = 0.0f;

    // First-person articulated player arms (upper arm + elbow-pivoted forearm/hand)
    static constexpr float ARM_UPPER_LEN = 0.34f;
    VboMesh armUpper;
    VboMesh armForearmL;
    VboMesh armForearmR;

    uint32_t totalVertices = 0;

    bool init();
    void destroy();
};
