#include "models.hpp"
#include <3ds.h>
#include <cmath>
#include <algorithm>

namespace {

// Palette matching pitfall3d/src/models/BaseModel.js
constexpr uint32_t C_LEAF_DARK   = 0x224818;
constexpr uint32_t C_LEAF_MID    = 0x387828;
constexpr uint32_t C_LEAF_LIGHT  = 0x4c9e36;
constexpr uint32_t C_TRUNK_DARK  = 0x542d0a;
constexpr uint32_t C_TRUNK_MID   = 0x784414;
constexpr uint32_t C_TRUNK_LIGHT = 0x9a5c20;
constexpr uint32_t C_LOG_CORE    = 0xb88a48;
constexpr uint32_t C_CROC_DARK   = 0x1c4818;
constexpr uint32_t C_CROC_MID    = 0x2c6c24;
constexpr uint32_t C_CROC_LIGHT  = 0x408832;
constexpr uint32_t C_VINE        = 0x3c6e28;
constexpr uint32_t C_VINE_KNOT   = 0x5c8e38;
constexpr uint32_t C_GOLD        = 0xf8d820;
constexpr uint32_t C_GOLD_SHINE  = 0xfff480;
constexpr uint32_t C_SILVER      = 0xc4c8d0;
constexpr uint32_t C_SILVER_SHINE= 0xffffff;
constexpr uint32_t C_DIAMOND     = 0x38d8f8;
constexpr uint32_t C_DIAMOND_BAND= 0xf8c820;
constexpr uint32_t C_BAG_BROWN   = 0xc89c38;
constexpr uint32_t C_BAG_BLACK   = 0x111111;
constexpr uint32_t C_HARRY_SHIRT = 0xc4b07b;
constexpr uint32_t C_HARRY_SKIN  = 0xe0aa80;

constexpr uint32_t C_PATH_BASE  = 0x9a7638;
constexpr uint32_t C_PATH_SHADE = 0x846128;

// Sparse pseudo-random pattern over (row 0..39, col 2..6) that repeats identically every screen
static bool isTrailDarkTile(int r, int c) {
    uint32_t h = ((uint32_t)r * 73856093u) ^ ((uint32_t)c * 19349663u) ^ 0x9e3779b9u;
    h ^= (h >> 13);
    h *= 0x85ebca6bu;
    h ^= (h >> 16);
    return (h % 7u) == 0u; // ~14% sparse speed-cue tiles
}

static VboMesh buildGroundVariant(GroundCutout cut, bool hasLogExitPit) {
    const uint32_t grassCol = 0x306c24;
    const uint32_t grassBdr = 0x489830;
    const uint32_t wallColX = 0x5a3e1c;
    const uint32_t wallColZ = 0x4a3216;
    const float yb = -1.35f;

    constexpr int ROWS = 40; // 40 * 1.5m = 60.0m
    constexpr int COLS = 9;  // x in -4..+4
    bool solid[ROWS][COLS];
    uint32_t cellCol[ROWS][COLS];

    for (int r = 0; r < ROWS; r++) {
        float z = r * 1.5f;
        float worldRelZ = -z - 0.75f; // center of this 1.5m tile relative to screen startZ (0 .. -60)
        bool overCentral = (cut == GCUT_CENTRAL_PIT) && (worldRelZ <= -20.0f && worldRelZ >= -40.0f);
        bool overShaft = false;
        if (cut == GCUT_HOLE_SINGLE) {
            overShaft = (fabsf(worldRelZ - (-30.0f)) <= 2.0f);
        } else if (cut == GCUT_HOLE_TRIPLE) {
            overShaft = (fabsf(worldRelZ - (-18.0f)) <= 1.5f) ||
                        (fabsf(worldRelZ - (-30.0f)) <= 1.5f) ||
                        (fabsf(worldRelZ - (-42.0f)) <= 1.5f);
        }
        bool overLogExit = hasLogExitPit && (r == 1);

        int iz = (int)lroundf(z);
        for (int c = 0; c < COLS; c++) {
            int x = c - 4;
            bool isEdge = (abs(x) >= 3);
            solid[r][c] = !overLogExit && (isEdge || (!overCentral && !overShaft));
            cellCol[r][c] = isEdge
                ? (((x + iz) & 1) == 0 ? grassBdr : grassCol)
                : (isTrailDarkTile(r, c) ? C_PATH_SHADE : C_PATH_BASE);
        }
    }

    std::vector<Vtx3D> verts;
    verts.reserve(ROWS * COLS * 6 + 240);

    auto pushTri = [&](const float p0[3], const float p1[3], const float p2[3],
                       float nx, float ny, float nz, uint32_t col) {
        float r = ((col >> 16) & 0xFF) / 255.0f;
        float g = ((col >> 8)  & 0xFF) / 255.0f;
        float b = (col & 0xFF)         / 255.0f;
        const float* pts[3] = {p0, p1, p2};
        for (int k = 0; k < 3; k++) {
            Vtx3D v;
            v.pos[0] = pts[k][0]; v.pos[1] = pts[k][1]; v.pos[2] = pts[k][2];
            v.nrm[0] = nx;        v.nrm[1] = ny;        v.nrm[2] = nz;
            v.clr[0] = r; v.clr[1] = g; v.clr[2] = b; v.clr[3] = 1.0f;
            verts.push_back(v);
        }
    };

    auto isSolid = [&](int r, int c) -> bool {
        if (r < 0 || r >= ROWS || c < 0 || c >= COLS) return true;
        return solid[r][c];
    };

    for (int r = 0; r < ROWS; r++) {
        float z0 = -(r + 1) * 1.5f;
        float z1 = -r * 1.5f;
        for (int c = 0; c < COLS; c++) {
            if (!solid[r][c]) continue;
            float x0 = (float)(c - 4) - 0.5f;
            float x1 = x0 + 1.0f;
            uint32_t col = cellCol[r][c];

            // Top face (+Y)
            {
                const float a[3] = {x0, 0.0f, z0}, b[3] = {x0, 0.0f, z1}, d[3] = {x1, 0.0f, z1}, e[3] = {x1, 0.0f, z0};
                pushTri(a, b, d, 0.0f, 1.0f, 0.0f, col);
                pushTri(a, d, e, 0.0f, 1.0f, 0.0f, col);
            }

            // Inner vertical pit walls where neighboring cell is empty
            if (!isSolid(r, c + 1)) { // +X face into pit
                const float a[3] = {x1, 0.0f, z1}, b[3] = {x1, yb, z1}, d[3] = {x1, yb, z0}, e[3] = {x1, 0.0f, z0};
                pushTri(a, b, d, 1.0f, 0.0f, 0.0f, wallColX);
                pushTri(a, d, e, 1.0f, 0.0f, 0.0f, wallColX);
            }
            if (!isSolid(r, c - 1)) { // -X face into pit
                const float a[3] = {x0, 0.0f, z0}, b[3] = {x0, yb, z0}, d[3] = {x0, yb, z1}, e[3] = {x0, 0.0f, z1};
                pushTri(a, b, d, -1.0f, 0.0f, 0.0f, wallColX);
                pushTri(a, d, e, -1.0f, 0.0f, 0.0f, wallColX);
            }
            if (!isSolid(r - 1, c)) { // +Z face into pit
                const float a[3] = {x0, 0.0f, z1}, b[3] = {x0, yb, z1}, d[3] = {x1, yb, z1}, e[3] = {x1, 0.0f, z1};
                pushTri(a, b, d, 0.0f, 0.0f, 1.0f, wallColZ);
                pushTri(a, d, e, 0.0f, 0.0f, 1.0f, wallColZ);
            }
            if (!isSolid(r + 1, c)) { // -Z face into pit
                const float a[3] = {x1, 0.0f, z0}, b[3] = {x1, yb, z0}, d[3] = {x0, yb, z0}, e[3] = {x0, 0.0f, z0};
                pushTri(a, b, d, 0.0f, 0.0f, -1.0f, wallColZ);
                pushTri(a, d, e, 0.0f, 0.0f, -1.0f, wallColZ);
            }
        }
    }

    VboMesh out;
    if (verts.empty()) return out;
    uint32_t vCount = (uint32_t)verts.size();
    Vtx3D* buf = (Vtx3D*)linearAlloc(vCount * sizeof(Vtx3D));
    if (!buf) return out;
    for (uint32_t i = 0; i < vCount; i++) buf[i] = verts[i];
    out.vbo = buf;
    out.vertexCount = vCount;
    return out;
}

// Solid-box slab Atari stepped-voxel tree (10 boxes = 120 tris / 360 verts, ~5x leaner for 60 FPS stereo on PICA200)
static void appendBox(std::vector<Vtx3D>& verts,
                      float x0, float y0, float z0,
                      float x1, float y1, float z1,
                      uint32_t rgb) {
    struct Face { float p[4][3]; float n[3]; float shade; };
    const Face faces[6] = {
        {{{x1,y1,z1},{x1,y0,z1},{x1,y0,z0},{x1,y1,z0}}, { 1, 0, 0}, 0.92f}, // +X
        {{{x0,y1,z0},{x0,y0,z0},{x0,y0,z1},{x0,y1,z1}}, {-1, 0, 0}, 0.92f}, // -X
        {{{x0,y1,z0},{x0,y1,z1},{x1,y1,z1},{x1,y1,z0}}, { 0, 1, 0}, 1.08f}, // +Y
        {{{x0,y0,z1},{x0,y0,z0},{x1,y0,z0},{x1,y0,z1}}, { 0,-1, 0}, 0.78f}, // -Y
        {{{x0,y1,z1},{x0,y0,z1},{x1,y0,z1},{x1,y1,z1}}, { 0, 0, 1}, 1.00f}, // +Z
        {{{x1,y1,z0},{x1,y0,z0},{x0,y0,z0},{x0,y1,z0}}, { 0, 0,-1}, 0.88f}, // -Z
    };
    float br = ((rgb >> 16) & 0xFF) / 255.0f;
    float bg = ((rgb >> 8)  & 0xFF) / 255.0f;
    float bb = (rgb & 0xFF)         / 255.0f;
    static const int triIdx[6] = {0, 1, 2, 0, 2, 3};
    for (int f = 0; f < 6; f++) {
        float sr = minf(1.0f, br * faces[f].shade);
        float sg = minf(1.0f, bg * faces[f].shade);
        float sb = minf(1.0f, bb * faces[f].shade);
        for (int k = 0; k < 6; k++) {
            int ci = triIdx[k];
            Vtx3D v;
            v.pos[0] = faces[f].p[ci][0];
            v.pos[1] = faces[f].p[ci][1];
            v.pos[2] = faces[f].p[ci][2];
            v.nrm[0] = faces[f].n[0];
            v.nrm[1] = faces[f].n[1];
            v.nrm[2] = faces[f].n[2];
            v.clr[0] = sr; v.clr[1] = sg; v.clr[2] = sb; v.clr[3] = 1.0f;
            verts.push_back(v);
        }
    }
}

static VboMesh buildTree() {
    std::vector<Vtx3D> verts;
    verts.reserve(10 * 36);

    // Trunk (2x9x2)
    appendBox(verts, -1.0f, 0.0f, -1.0f,  1.0f,  9.0f,  1.0f, C_TRUNK_MID);
    // 4 root blocks at base
    appendBox(verts,  1.0f, 0.0f, -0.5f,  2.0f,  1.0f,  0.5f, C_TRUNK_DARK);
    appendBox(verts, -2.0f, 0.0f, -0.5f, -1.0f,  1.0f,  0.5f, C_TRUNK_DARK);
    appendBox(verts, -0.5f, 0.0f,  1.0f,  0.5f,  1.0f,  2.0f, C_TRUNK_DARK);
    appendBox(verts, -0.5f, 0.0f, -2.0f,  0.5f,  1.0f, -1.0f, C_TRUNK_DARK);
    // 5 stepped Atari canopy slabs (y = 7..13)
    appendBox(verts, -2.5f,  7.0f, -2.5f,  2.5f,  8.0f,  2.5f, C_LEAF_DARK);
    appendBox(verts, -3.5f,  8.0f, -3.5f,  3.5f,  9.5f,  3.5f, C_LEAF_MID);
    appendBox(verts, -3.2f,  9.5f, -3.2f,  3.2f, 11.0f,  3.2f, C_LEAF_LIGHT);
    appendBox(verts, -2.3f, 11.0f, -2.3f,  2.3f, 12.0f,  2.3f, C_LEAF_MID);
    appendBox(verts, -1.3f, 12.0f, -1.3f,  1.3f, 13.0f,  1.3f, C_LEAF_LIGHT);

    VboMesh out;
    uint32_t vCount = (uint32_t)verts.size();
    Vtx3D* buf = (Vtx3D*)linearAlloc(vCount * sizeof(Vtx3D));
    if (!buf) return out;
    for (uint32_t i = 0; i < vCount; i++) buf[i] = verts[i];
    out.vbo = buf;
    out.vertexCount = vCount;
    return out;
}

static VboMesh buildLog() {
    VoxelBuilder vb;
    const float voxelSize = 0.36f; // Doubled voxel size, halved count -> exact same 6.84m x 0.9m log size!
    const int length = 19;
    const int radius = 1;
    for (int x = -length / 2; x <= length / 2; x++) {
        for (int y = -radius; y <= radius; y++) {
            for (int z = -radius; z <= radius; z++) {
                float dist = sqrtf((float)(y * y + z * z));
                if (dist <= radius + 0.25f) {
                    uint32_t col = C_TRUNK_MID;
                    if (x == -length / 2 || x == length / 2) {
                        col = (dist < 0.6f) ? C_LOG_CORE : C_TRUNK_LIGHT;
                    } else if (dist > 0.7f) {
                        col = ((x + y) & 1) == 0 ? C_TRUNK_DARK : C_TRUNK_MID;
                    }
                    vb.add(x, y + radius, z, col);
                }
            }
        }
    }
    return vb.build(voxelSize, 1);
}

static VboMesh buildVine() {
    VoxelBuilder vb;
    const int length = 24;
    const float voxelSize = 0.28f;
    // Extend top stalk upward (+1.12m above pivotY=9.0m) so it disappears into the overhead cloud mist
    for (int i = -4; i < length; i++) {
        bool isKnot = (i % 4 == 0);
        vb.add(0, -i, 0, isKnot ? C_VINE_KNOT : C_VINE);
        if (isKnot) {
            vb.add(1, -i, 0, C_VINE_KNOT);
            vb.add(-1, -i, 0, C_VINE_KNOT);
        }
    }
    for (int x = -2; x <= 2; x++) {
        vb.add(x, -length, 0, C_VINE_KNOT);
        vb.add(x, -length - 1, 0, C_TRUNK_LIGHT);
    }
    return vb.build(voxelSize, 0);
}

static VboMesh buildCrocBase() {
    VoxelBuilder vb;
    const float vs = 0.22f;
    for (int z = -5; z <= 2; z++) {
        for (int x = -4; x <= 4; x++) {
            vb.add(x, 0, z, C_CROC_DARK);
            vb.add(x, 1, z, ((x + z) & 1) == 0 ? C_CROC_MID : C_CROC_DARK);
            bool isRim = (abs(x) == 4 || z == -5);
            uint32_t topCol;
            if (isRim) topCol = C_CROC_DARK;
            else if (abs(x) <= 1 && (z == -2 || z == -4 || z == 0)) topCol = C_GOLD;
            else topCol = ((x + z) & 1) == 0 ? 0x4cd038 : 0x3aa02c;
            vb.add(x, 2, z, topCol);
        }
    }
    for (int z = 3; z <= 12; z++) {
        int width = z > 8 ? 2 : 3;
        for (int x = -width; x <= width; x++) {
            bool isRim = (abs(x) == width || z == 12);
            vb.add(x, 0, z, isRim ? C_CROC_DARK : 0xd81818);
            // Solid dark-green hinge cheeks at z == 3
            if (z == 3 && abs(x) == width) {
                vb.add(x, 1, z, C_CROC_DARK);
            }
            // Symmetric lower white teeth interlocking with upper jaw teeth
            bool isTooth = (abs(x) == width && (z == 4 || z == 8)) || (z == 12 && abs(x) == 2);
            if (isTooth) {
                vb.add(x, 1, z, 0xffffff);
            }
        }
    }
    return vb.build(vs, 3);
}

static VboMesh buildCrocUpperJaw() {
    VoxelBuilder vb;
    const float vs = 0.22f;
    for (int z = 0; z <= 9; z++) {
        int width = z > 5 ? 2 : 3;
        for (int x = -width; x <= width; x++) {
            // Interlocking upper white teeth (world y = 1 when jaw pivot sits at y = 2*vs)
            bool isTooth = (abs(x) == width && (z == 3 || z == 7)) || (z == 9 && abs(x) == 1);
            if (isTooth) vb.add(x, -1, z, 0xffffff);
            // Green upper snout (world y = 2 when closed, flush with skull top)
            bool isNostril = (z == 9 && abs(x) == 1);
            uint32_t topCol = isNostril ? 0x111111 : (((x + z) & 1) == 0 ? C_CROC_LIGHT : C_CROC_MID);
            vb.add(x, 0, z, topCol);
            // Brow ridge between the eyes
            if (z <= 4 && abs(x) <= 1) vb.add(x, 1, z, C_CROC_LIGHT);
        }
    }
    return vb.build(vs, 3);
}

static VboMesh buildCampfireBase() {
    VoxelBuilder vb;
    const float vs = 0.24f;
    const uint32_t stoneCols[5] = {0x3e3e3e, 0x555555, 0x6c6c6c, 0x4a4a4a, 0x787878};
    for (int x = -5; x <= 5; x++) {
        for (int z = -5; z <= 5; z++) {
            float dist = sqrtf((float)(x * x + z * z));
            if (dist >= 3.2f && dist <= 4.8f) {
                uint32_t col = stoneCols[abs(x * 3 + z * 7) % 5];
                vb.add(x, 0, z, col);
                if (((x + z) & 1) == 0) vb.add(x, 1, z, col);
            } else if (dist <= 3.2f) {
                vb.add(x, 0, z, 0x1c1816);
                uint32_t coal = ((x + z) % 3 == 0) ? 0xff2800 : (((x * z) & 1) == 0 ? 0xff7700 : 0x441808);
                vb.add(x, 1, z, coal);
            }
        }
    }
    auto addLog = [&](int x1, int y1, int z1, int x2, int y2, int z2) {
        const int steps = 7;
        for (int s = 0; s <= steps; s++) {
            float t = s / (float)steps;
            int lx = (int)lroundf(x1 + (x2 - x1) * t);
            int ly = (int)lroundf(y1 + (y2 - y1) * t);
            int lz = (int)lroundf(z1 + (z2 - z1) * t);
            uint32_t col = (s >= 2 && s <= 5) ? 0x180c04 : ((s & 1) == 0 ? 0x6c3810 : 0x482408);
            vb.add(lx, ly, lz, col);
            vb.add(lx, ly, lz + 1, col);
        }
    };
    addLog(-4, 1, -2, 2, 3, 2);
    addLog(4, 1, -2, -2, 3, 2);
    addLog(-2, 1, 4, 2, 3, -3);
    addLog(2, 1, 4, -2, 3, -3);
    return vb.build(vs, 2);
}

static VboMesh buildFireCore() {
    VoxelBuilder vb;
    const float vs = 0.24f * 1.1f;
    vb.add(0,1,0,0xffffff); vb.add(-1,1,0,0xfffb80); vb.add(1,1,0,0xfffb80);
    vb.add(0,1,-1,0xfffb80); vb.add(0,1,1,0xfffb80);
    vb.add(0,2,0,0xffffff); vb.add(-1,2,0,0xffe600); vb.add(1,2,0,0xffe600);
    vb.add(0,2,-1,0xffe600); vb.add(0,2,1,0xffe600);
    vb.add(0,3,0,0xfffb80); vb.add(0,4,0,0xffe600); vb.add(0,5,0,0xffaa00);
    return vb.build(vs, 2);
}

static VboMesh buildFireMain() {
    VoxelBuilder vb;
    const float vs = 0.24f;
    vb.add(0,1,0,0xff9900); vb.add(-1,2,0,0xff6600); vb.add(1,2,0,0xff6600);
    vb.add(0,2,-1,0xff4400); vb.add(0,2,1,0xff4400);
    vb.add(0,3,0,0xffaa00); vb.add(-1,3,0,0xff3300); vb.add(1,3,0,0xff3300);
    vb.add(0,4,0,0xff7700); vb.add(0,5,0,0xff4400); vb.add(0,6,0,0xee1100);
    vb.add(0,7,0,0xcc0000); vb.add(0,8,0,0x990000);
    return vb.build(vs, 2);
}

static VboMesh buildFireSide(int side) {
    VoxelBuilder vb;
    const float vs = 0.24f * 0.9f;
    vb.add(0,1,0, side < 0 ? 0xff7700 : 0xff8800);
    vb.add(side,2,0,0xff5500); vb.add(0,2, side < 0 ? 1 : -1,0xff3300);
    vb.add(side,3,0,0xff2200); vb.add(side,4,0,0xe61100); vb.add(0,5,0,0xcc0000);
    return vb.build(vs, 2);
}

static VboMesh buildScorpion() {
    VoxelBuilder vb;
    const float vs = 0.22f;
    const uint32_t RED = 0xff2800, DARK = 0x780c00, BLK = 0x121212, GOLD = 0xffcc00, GLOW = 0xffea00;
    for (int z = -4; z <= 3; z++) {
        for (int x = -2; x <= 2; x++) {
            vb.add(x, 1, z, ((x + z) & 1) == 0 ? RED : DARK);
            if (abs(x) <= 1) vb.add(x, 2, z, (z % 2 == 0) ? BLK : GOLD);
        }
    }
    // Pincers
    vb.add(-2,1,4,DARK); vb.add(-3,1,4,RED); vb.add(-4,1,5,BLK); vb.add(-4,2,5,RED);
    vb.add(-5,1,6,RED); vb.add(-5,2,6,GOLD); vb.add(-3,1,6,RED); vb.add(-3,2,6,GOLD);
    vb.add( 2,1,4,DARK); vb.add( 3,1,4,RED); vb.add( 4,1,5,BLK); vb.add( 4,2,5,RED);
    vb.add( 5,1,6,RED); vb.add( 5,2,6,GOLD); vb.add( 3,1,6,RED); vb.add( 3,2,6,GOLD);
    // 8 legs
    const int legZs[4] = {-3, -1, 1, 2};
    for (int i = 0; i < 4; i++) {
        int sw = (i == 0) ? -1 : (i == 3 ? 1 : 0);
        int z = legZs[i] + sw;
        vb.add(-3,2,z,RED); vb.add(-4,1,z,BLK); vb.add(-5,0,z,GOLD);
        vb.add( 3,2,z,RED); vb.add( 4,1,z,BLK); vb.add( 5,0,z,GOLD);
    }
    // Arched tail
    vb.add(0,2,-5,BLK); vb.add(-1,2,-5,RED); vb.add(1,2,-5,RED);
    vb.add(0,3,-6,GOLD); vb.add(-1,3,-6,BLK); vb.add(1,3,-6,BLK);
    vb.add(0,4,-6,RED); vb.add(-1,4,-6,GOLD); vb.add(1,4,-6,GOLD);
    vb.add(0,5,-5,BLK); vb.add(-1,5,-5,RED); vb.add(1,5,-5,RED);
    vb.add(0,5,-4,GOLD); vb.add(-1,5,-4,BLK); vb.add(1,5,-4,BLK);
    vb.add(0,5,-3,GLOW); vb.add(-1,5,-3,GLOW); vb.add(1,5,-3,GLOW); vb.add(0,6,-3,GLOW);
    vb.add(0,4,-2,BLK); vb.add(0,4,-1,GOLD);
    return vb.build(vs, 2);
}

static VboMesh buildSnakeBody() {
    VoxelBuilder vb;
    const float vs = 0.12f;
    const uint32_t BLK = 0x181818, GRY = 0x444444;
    for (int y = 0; y <= 3; y++) {
        float r = 5.5f - y * 0.8f;
        for (int x = -6; x <= 6; x++) {
            for (int z = -6; z <= 6; z++) {
                if (y == 0 && z < -4 && abs(x) < 2) continue;
                float d = sqrtf((float)(x * x + z * z));
                if (d <= r) {
                    uint32_t c = BLK;
                    if (y == 1 && d > r - 2.0f) c = GRY;
                    if (y == 2 && d > r - 1.5f && z < 0) c = GRY;
                    vb.add(x, y, z, c);
                }
            }
        }
    }
    for (int y = 4; y <= 8; y++) {
        for (int x = -1; x <= 1; x++) {
            for (int z = -1; z <= 2; z++) {
                vb.add(x, y, z, (z >= 1) ? GRY : BLK);
            }
        }
    }
    for (int y = 6; y <= 10; y++) {
        int hw = (y == 6 || y == 10) ? 2 : 3;
        for (int x = -hw; x <= hw; x++) {
            for (int z = -1; z <= 1; z++) {
                if (x >= -1 && x <= 1 && z >= -1 && z <= 2) continue;
                if (abs(x) == hw && z == 1) continue;
                vb.add(x, y, z, (z == 1) ? GRY : BLK);
            }
        }
    }
    for (int y = 9; y <= 11; y++) {
        for (int x = -2; x <= 2; x++) {
            for (int z = 0; z <= 4; z++) {
                if (abs(x) == 2 && (z == 0 || z >= 3)) continue;
                if (y == 11 && z >= 3) continue;
                vb.add(x, y, z, BLK);
            }
        }
    }
    return vb.build(vs, 2);
}

static VboMesh buildSnakeTongue() {
    VoxelBuilder vb;
    vb.add(0,0,0,0xff3333); vb.add(-1,0,1,0xff3333); vb.add(1,0,1,0xff3333);
    return vb.build(0.06f, 0);
}

static VboMesh buildSnakeTail() {
    VoxelBuilder vb;
    for (int z = 0; z >= -4; z--) {
        uint32_t c = (z <= -3) ? 0x444444 : 0x181818;
        int w = (z >= -1) ? 1 : 0;
        for (int x = -w; x <= w; x++) vb.add(x, 0, z, c);
    }
    return vb.build(0.12f, 0);
}

static VboMesh buildTreasureBar(bool isGold) {
    VoxelBuilder vb;
    uint32_t base = isGold ? C_GOLD : C_SILVER;
    uint32_t shine = isGold ? C_GOLD_SHINE : C_SILVER_SHINE;
    for (int x = -3; x <= 3; x++)
        for (int y = 0; y <= 2; y++)
            for (int z = -2; z <= 2; z++)
                vb.add(x, y, z, (x == 3 || y == 2) ? shine : base);
    return vb.build(0.22f, 2);
}

static VboMesh buildTreasureDiamond() {
    VoxelBuilder vb;
    for (int y = 0; y <= 1; y++)
        for (int x = -2; x <= 2; x++)
            for (int z = -2; z <= 2; z++)
                if (abs(x) == 2 || abs(z) == 2) vb.add(x, y, z, C_DIAMOND_BAND);
    for (int y = 2; y <= 4; y++) {
        int w = (y == 3) ? 2 : 1;
        for (int x = -w; x <= w; x++)
            for (int z = -w; z <= w; z++)
                vb.add(x, y, z, C_DIAMOND);
    }
    return vb.build(0.22f, 2);
}

static VboMesh buildTreasureMoney() {
    VoxelBuilder vb;
    for (int y = 0; y <= 5; y++) {
        int r = (y <= 3) ? 3 : 2;
        for (int x = -r; x <= r; x++) {
            for (int z = -r; z <= r; z++) {
                uint32_t col = C_BAG_BROWN;
                if (z == r && y >= 1 && y <= 3) {
                    if (x == 0 || (y == 3 && x == -1) || (y == 1 && x == 1)) col = C_BAG_BLACK;
                }
                vb.add(x, y, z, col);
            }
        }
    }
    vb.addBox(-1, 6, -1, 1, 6, 1, C_TRUNK_LIGHT);
    return vb.build(0.22f, 2);
}

static VboMesh buildBrickWallMortar() {
    // Thin mortar backing sheet (9m x 5m)
    VoxelBuilder vb;
    vb.addBox(0, 0, 0, 8, 4, 0, 0xa89c88);
    return vb.build(1.0f, 0); // Use scale in renderer for exact 9x5x0.25 sheet
}

static VboMesh buildBrickWallBricks() {
    // Brick pattern matching BrickWallModel.js (9m x 5m x 1m) using voxelSize=0.5 for lean PICA200 tris
    VoxelBuilder vb;
    const uint32_t cols[5] = {0x6e2a1e, 0x773120, 0x7e3a25, 0x65251b, 0x74402a};
    const int W = 18, H = 10, D = 2;
    int course = 0;
    for (int cy = 0; cy + 1 < H; cy += 2, course++) {
        int off = (course & 1) * 2;
        int colIdx = 0;
        for (int bx = -off; bx < W; bx += 4, colIdx++) {
            int from = std::max(bx, 0);
            int to = std::min(bx + 3, W);
            if (to <= from) continue;
            uint32_t h = ((uint32_t)(course * 73856093) ^ (uint32_t)(colIdx * 19349663) ^ 83492791u);
            uint32_t c = cols[h % 5];
            for (int x = from; x < to; x++)
                for (int y = cy; y < cy + 2 && y < H; y++)
                    for (int z = 0; z < D; z++)
                        vb.add(x, y, z, c);
        }
    }
    return vb.build(0.5f, 0);
}

static VboMesh buildPlayerArmUpper() {
    std::vector<Vtx3D> verts;
    verts.reserve(3 * 36);
    // Ordered back-to-front for clean depthless painter's order (shoulder pivot at 0,0,0; elbow at y=-0.34)
    appendBox(verts, -0.056f, -0.36f, -0.056f,  0.056f, -0.30f,  0.056f, C_HARRY_SKIN);
    appendBox(verts, -0.072f, -0.32f, -0.072f,  0.072f, -0.26f,  0.072f, 0xb09a64);
    appendBox(verts, -0.066f, -0.27f, -0.066f,  0.066f,  0.12f,  0.066f, C_HARRY_SHIRT);

    VboMesh out;
    uint32_t vCount = (uint32_t)verts.size();
    Vtx3D* buf = (Vtx3D*)linearAlloc(vCount * sizeof(Vtx3D));
    if (!buf) return out;
    for (uint32_t i = 0; i < vCount; i++) buf[i] = verts[i];
    out.vbo = buf;
    out.vertexCount = vCount;
    return out;
}

static VboMesh buildPlayerForearm(bool isLeft) {
    std::vector<Vtx3D> verts;
    verts.reserve(4 * 36);
    // Ordered back-to-front from fist (-Z) toward elbow pivot (0,0,0)
    appendBox(verts, -0.058f, -0.058f, -0.32f,  0.058f,  0.058f, -0.22f, C_HARRY_SKIN);
    if (isLeft) {
        appendBox(verts,  0.050f,  0.010f, -0.29f,  0.082f,  0.060f, -0.23f, 0xd6a076);
    } else {
        appendBox(verts, -0.082f,  0.010f, -0.29f, -0.050f,  0.060f, -0.23f, 0xd6a076);
    }
    appendBox(verts, -0.048f, -0.048f, -0.23f,  0.048f,  0.048f, -0.18f, 0xd29c72);
    appendBox(verts, -0.055f, -0.055f, -0.19f,  0.055f,  0.055f,  0.04f, C_HARRY_SKIN);

    VboMesh out;
    uint32_t vCount = (uint32_t)verts.size();
    Vtx3D* buf = (Vtx3D*)linearAlloc(vCount * sizeof(Vtx3D));
    if (!buf) return out;
    for (uint32_t i = 0; i < vCount; i++) buf[i] = verts[i];
    out.vbo = buf;
    out.vertexCount = vCount;
    return out;
}

static VboMesh buildQuicksandHalfSegment(float x0, float x1, float z0, float z1) {
    std::vector<Vtx3D> verts;
    verts.reserve(96);

    auto pushQuad = [&](const float p0[3], const float p1[3], const float p2[3], const float p3[3],
                        float nx, float ny, float nz, uint32_t rgb, float shade) {
        float r = minf(1.0f, (((rgb >> 16) & 0xFF) / 255.0f) * shade);
        float g = minf(1.0f, (((rgb >> 8)  & 0xFF) / 255.0f) * shade);
        float b = minf(1.0f, ((rgb & 0xFF)         / 255.0f) * shade);
        const float* pts[4] = {p0, p1, p2, p3};
        static const int triIdx[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++) {
            Vtx3D v;
            v.pos[0] = pts[triIdx[k]][0];
            v.pos[1] = pts[triIdx[k]][1];
            v.pos[2] = pts[triIdx[k]][2];
            v.nrm[0] = nx; v.nrm[1] = ny; v.nrm[2] = nz;
            v.clr[0] = r; v.clr[1] = g; v.clr[2] = b; v.clr[3] = 1.0f;
            verts.push_back(v);
        }
    };

    // Subdivide top surface on the exact same (r, c) trail grid as buildGroundVariant()
    // Pit center is at screen z = -30.0, so row r (screen [-(r+1)*1.5, -r*1.5]) maps to pit-local [30-(r+1)*1.5, 30-r*1.5].
    for (int r = 13; r <= 26; r++) {
        float rz0 = 30.0f - (r + 1) * 1.5f;
        float rz1 = 30.0f - r * 1.5f;
        float cz0 = maxf(z0, rz0);
        float cz1 = minf(z1, rz1);
        if (cz1 - cz0 <= 1e-4f) continue;
        for (int c = 2; c <= 6; c++) {
            float cx0 = (float)(c - 4) - 0.5f;
            float cx1 = cx0 + 1.0f;
            float qx0 = maxf(x0, cx0);
            float qx1 = minf(x1, cx1);
            if (qx1 - qx0 <= 1e-4f) continue;
            uint32_t col = isTrailDarkTile(r, c) ? C_PATH_SHADE : C_PATH_BASE;
            const float a[3] = {qx0, 0.0f, cz0}, b[3] = {qx0, 0.0f, cz1},
                        d[3] = {qx1, 0.0f, cz1}, e[3] = {qx1, 0.0f, cz0};
            pushQuad(a, b, d, e, 0.0f, 1.0f, 0.0f, col, 1.0f);
        }
    }

    // Underside & vertical dirt sides start at y=-0.02 so no dark brown seam bleeds when closed
    const float yTop = -0.02f;
    const float yBot = -0.90f;
    const uint32_t dirtCol = 0x543614;
    struct SideFace { float p[4][3]; float n[3]; float shade; };
    const SideFace sides[5] = {
        {{{x1,yTop,z1},{x1,yBot,z1},{x1,yBot,z0},{x1,yTop,z0}}, { 1, 0, 0}, 0.92f}, // +X
        {{{x0,yTop,z0},{x0,yBot,z0},{x0,yBot,z1},{x0,yTop,z1}}, {-1, 0, 0}, 0.92f}, // -X
        {{{x0,yBot,z1},{x0,yBot,z0},{x1,yBot,z0},{x1,yBot,z1}}, { 0,-1, 0}, 0.78f}, // -Y
        {{{x0,yTop,z1},{x0,yBot,z1},{x1,yBot,z1},{x1,yTop,z1}}, { 0, 0, 1}, 1.00f}, // +Z
        {{{x1,yTop,z0},{x1,yBot,z0},{x0,yBot,z0},{x0,yTop,z0}}, { 0, 0,-1}, 0.88f}, // -Z
    };
    for (int f = 0; f < 5; f++) {
        pushQuad(sides[f].p[0], sides[f].p[1], sides[f].p[2], sides[f].p[3],
                 sides[f].n[0], sides[f].n[1], sides[f].n[2], dirtCol, sides[f].shade);
    }

    VboMesh out;
    uint32_t vCount = (uint32_t)verts.size();
    Vtx3D* buf = (Vtx3D*)linearAlloc(vCount * sizeof(Vtx3D));
    if (!buf) return out;
    for (uint32_t i = 0; i < vCount; i++) buf[i] = verts[i];
    out.vbo = buf;
    out.vertexCount = vCount;
    return out;
}

static void addVerts(uint32_t& total, const VboMesh& m) {
    total += m.vertexCount;
}

} // namespace

bool ModelLibrary::init() {
    totalVertices = 0;

    unitBox   = buildUnitBoxMesh();   addVerts(totalVertices, unitBox);
    unitPlane = buildUnitPlaneMesh(); addVerts(totalVertices, unitPlane);
    unitCone  = buildUnitConeMesh(6); addVerts(totalVertices, unitCone);

    for (int c = 0; c < GCUT_COUNT; c++) {
        for (int p = 0; p < 2; p++) {
            ground[c][p] = buildGroundVariant((GroundCutout)c, p != 0);
            addVerts(totalVertices, ground[c][p]);
        }
    }

    tree            = buildTree();            addVerts(totalVertices, tree);
    log             = buildLog();             addVerts(totalVertices, log);
    vine            = buildVine();            addVerts(totalVertices, vine);
    brickWallMortar = buildBrickWallMortar(); addVerts(totalVertices, brickWallMortar);
    brickWallBricks = buildBrickWallBricks(); addVerts(totalVertices, brickWallBricks);

    crocBase     = buildCrocBase();     addVerts(totalVertices, crocBase);
    crocUpperJaw = buildCrocUpperJaw(); addVerts(totalVertices, crocUpperJaw);

    fireBase  = buildCampfireBase(); addVerts(totalVertices, fireBase);
    fireCore  = buildFireCore();     addVerts(totalVertices, fireCore);
    fireMain  = buildFireMain();     addVerts(totalVertices, fireMain);
    fireSide1 = buildFireSide(-1);   addVerts(totalVertices, fireSide1);
    fireSide2 = buildFireSide( 1);   addVerts(totalVertices, fireSide2);

    scorpion    = buildScorpion();    addVerts(totalVertices, scorpion);
    snakeBody   = buildSnakeBody();   addVerts(totalVertices, snakeBody);
    snakeTongue = buildSnakeTongue(); addVerts(totalVertices, snakeTongue);
    snakeTail   = buildSnakeTail();   addVerts(totalVertices, snakeTail);

    treasureMoney   = buildTreasureMoney();       addVerts(totalVertices, treasureMoney);
    treasureSilver  = buildTreasureBar(false);    addVerts(totalVertices, treasureSilver);
    treasureGold    = buildTreasureBar(true);     addVerts(totalVertices, treasureGold);
    treasureDiamond = buildTreasureDiamond();     addVerts(totalVertices, treasureDiamond);

    // Opening Quicksand 12 seamless segments matching GCUT_CENTRAL_PIT (x in [-2.5, 2.5], z in [-10.5, 10.5])
    qsBaseOffset = 0.0f;
    const float qsHalfLen = 10.5f;
    const float segLen = (qsHalfLen * 2.0f) / (float)QS_SEGMENTS; // 1.75m
    for (int s = 0; s < QS_SEGMENTS; s++) {
        float zHi = qsHalfLen - s * segLen;
        float zLo = qsHalfLen - (s + 1) * segLen;
        qsSegL[s] = buildQuicksandHalfSegment(-2.5f, 0.0f, zLo, zHi);
        qsSegR[s] = buildQuicksandHalfSegment( 0.0f, 2.5f, zLo, zHi);
        addVerts(totalVertices, qsSegL[s]);
        addVerts(totalVertices, qsSegR[s]);
        qsSegMinOff[s] = zLo;
        qsSegMaxOff[s] = zHi;
    }

    armUpper    = buildPlayerArmUpper();    addVerts(totalVertices, armUpper);
    armForearmL = buildPlayerForearm(true);  addVerts(totalVertices, armForearmL);
    armForearmR = buildPlayerForearm(false); addVerts(totalVertices, armForearmR);

    return unitBox.valid() && tree.valid() && log.valid();
}

void ModelLibrary::destroy() {
    unitBox.destroy();
    unitPlane.destroy();
    unitCone.destroy();
    for (int c = 0; c < GCUT_COUNT; c++)
        for (int p = 0; p < 2; p++)
            ground[c][p].destroy();
    tree.destroy();
    log.destroy();
    vine.destroy();
    brickWallMortar.destroy();
    brickWallBricks.destroy();
    crocBase.destroy();
    crocUpperJaw.destroy();
    fireBase.destroy();
    fireCore.destroy();
    fireMain.destroy();
    fireSide1.destroy();
    fireSide2.destroy();
    scorpion.destroy();
    snakeBody.destroy();
    snakeTongue.destroy();
    snakeTail.destroy();
    treasureMoney.destroy();
    treasureSilver.destroy();
    treasureGold.destroy();
    treasureDiamond.destroy();
    qsPitWalls.destroy();
    for (int s = 0; s < QS_SEGMENTS; s++) {
        qsSegL[s].destroy();
        qsSegR[s].destroy();
    }
    armUpper.destroy();
    armForearmL.destroy();
    armForearmR.destroy();
    totalVertices = 0;
}
