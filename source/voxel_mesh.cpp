#include "voxel_mesh.hpp"
#ifdef __3DS__
#include <3ds.h>
#endif
#include <cstring>
#include <cmath>
#include <unordered_set>
#include <algorithm>

Vtx3D* allocMeshVerts(uint32_t count) {
    if (count == 0) return nullptr;
#ifdef __3DS__
    return (Vtx3D*)linearAlloc(count * sizeof(Vtx3D));
#else
    return new Vtx3D[count];
#endif
}

void freeMeshVerts(Vtx3D* ptr) {
    if (!ptr) return;
#ifdef __3DS__
    linearFree(ptr);
#else
    delete[] ptr;
#endif
}

void VboMesh::destroy() {
    if (vbo) {
        freeMeshVerts(vbo);
        vbo = nullptr;
    }
#ifndef __3DS__
    gpuHandle = 0;
#endif
    vertexCount = 0;
}

namespace {

struct FaceDef {
    int dir[3];
    int corners[6][3];
    float normal[3];
    float shade;
};

// Winding matches pitfall3d/src/voxel.js (CCW when viewed from outside)
const FaceDef kFaces[6] = {
    // Right (+X)
    {{ 1, 0, 0}, {{1,1,1},{1,0,1},{1,0,0},{1,1,1},{1,0,0},{1,1,0}}, { 1, 0, 0}, 0.92f},
    // Left (-X)
    {{-1, 0, 0}, {{0,1,0},{0,0,0},{0,0,1},{0,1,0},{0,0,1},{0,1,1}}, {-1, 0, 0}, 0.92f},
    // Top (+Y)
    {{ 0, 1, 0}, {{0,1,0},{0,1,1},{1,1,1},{0,1,0},{1,1,1},{1,1,0}}, { 0, 1, 0}, 1.08f},
    // Bottom (-Y)
    {{ 0,-1, 0}, {{0,0,1},{0,0,0},{1,0,0},{0,0,1},{1,0,0},{1,0,1}}, { 0,-1, 0}, 0.78f},
    // Front (+Z)
    {{ 0, 0, 1}, {{0,1,1},{0,0,1},{1,0,1},{0,1,1},{1,0,1},{1,1,1}}, { 0, 0, 1}, 1.00f},
    // Back (-Z)
    {{ 0, 0,-1}, {{1,1,0},{1,0,0},{0,0,0},{1,1,0},{0,0,0},{0,1,0}}, { 0, 0,-1}, 0.88f},
};

static inline uint64_t packCoord(int x, int y, int z) {
    uint64_t ux = (uint64_t)(uint32_t)(x + 32768) & 0xFFFFFULL;
    uint64_t uy = (uint64_t)(uint32_t)(y + 32768) & 0xFFFFFULL;
    uint64_t uz = (uint64_t)(uint32_t)(z + 32768) & 0xFFFFFULL;
    return (ux << 40) | (uy << 20) | uz;
}

} // namespace

void VoxelBuilder::clear() {
    m_cells.clear();
}

void VoxelBuilder::add(int x, int y, int z, uint32_t rgb) {
    m_cells.push_back({(int16_t)x, (int16_t)y, (int16_t)z, rgb});
}

void VoxelBuilder::addBox(int x0, int y0, int z0, int x1, int y1, int z1, uint32_t rgb) {
    for (int y = y0; y <= y1; y++) {
        for (int z = z0; z <= z1; z++) {
            for (int x = x0; x <= x1; x++) {
                add(x, y, z, rgb);
            }
        }
    }
}

VboMesh VoxelBuilder::build(float voxelSize, int centerMode) {
    VboMesh out;
    if (m_cells.empty()) return out;

    // Deduplicate voxels preserving first occurrence (same as voxel.js)
    std::unordered_set<uint64_t> occupied;
    occupied.reserve(m_cells.size() * 2);
    std::vector<VoxelCell> unique;
    unique.reserve(m_cells.size());

    int minX = 100000, maxX = -100000;
    int minY = 100000, maxY = -100000;
    int minZ = 100000, maxZ = -100000;

    for (const auto& c : m_cells) {
        uint64_t key = packCoord(c.x, c.y, c.z);
        if (!occupied.insert(key).second) continue;
        unique.push_back(c);
        if (c.x < minX) minX = c.x;
        if (c.x > maxX) maxX = c.x;
        if (c.y < minY) minY = c.y;
        if (c.y > maxY) maxY = c.y;
        if (c.z < minZ) minZ = c.z;
        if (c.z > maxZ) maxZ = c.z;
    }

    float offX = 0.0f, offY = 0.0f, offZ = 0.0f;
    if (centerMode == 1) {
        offX = (minX + maxX + 1) * 0.5f;
        offY = (minY + maxY + 1) * 0.5f;
        offZ = (minZ + maxZ + 1) * 0.5f;
    } else if (centerMode == 2) {
        offX = (minX + maxX + 1) * 0.5f;
        offY = (float)minY;
        offZ = (minZ + maxZ + 1) * 0.5f;
    } else if (centerMode == 3) {
        // Center X only while preserving Y and Z pivot coordinates
        offX = (minX + maxX + 1) * 0.5f;
    }

    // Count exposed faces first so we allocate exact linear RAM once
    uint32_t exposedFaces = 0;
    for (const auto& v : unique) {
        for (int f = 0; f < 6; f++) {
            uint64_t nk = packCoord(v.x + kFaces[f].dir[0],
                                    v.y + kFaces[f].dir[1],
                                    v.z + kFaces[f].dir[2]);
            if (occupied.find(nk) == occupied.end()) exposedFaces++;
        }
    }

    if (exposedFaces == 0) return out;

    uint32_t vCount = exposedFaces * 6;
    Vtx3D* buf = allocMeshVerts(vCount);
    if (!buf) return out;

    uint32_t idx = 0;
    for (const auto& v : unique) {
        float br = ((v.rgb >> 16) & 0xFF) / 255.0f;
        float bg = ((v.rgb >> 8)  & 0xFF) / 255.0f;
        float bb = (v.rgb & 0xFF)         / 255.0f;
        for (int f = 0; f < 6; f++) {
            const FaceDef& fd = kFaces[f];
            uint64_t nk = packCoord(v.x + fd.dir[0], v.y + fd.dir[1], v.z + fd.dir[2]);
            if (occupied.find(nk) != occupied.end()) continue;

            float sr = minf(1.0f, br * fd.shade);
            float sg = minf(1.0f, bg * fd.shade);
            float sb = minf(1.0f, bb * fd.shade);

            for (int k = 0; k < 6; k++) {
                Vtx3D& vt = buf[idx++];
                vt.pos[0] = (v.x + fd.corners[k][0] - offX) * voxelSize;
                vt.pos[1] = (v.y + fd.corners[k][1] - offY) * voxelSize;
                vt.pos[2] = (v.z + fd.corners[k][2] - offZ) * voxelSize;
                vt.nrm[0] = fd.normal[0];
                vt.nrm[1] = fd.normal[1];
                vt.nrm[2] = fd.normal[2];
                vt.clr[0] = sr;
                vt.clr[1] = sg;
                vt.clr[2] = sb;
                vt.clr[3] = 1.0f;
            }
        }
    }

    out.vbo = buf;
    out.vertexCount = vCount;
    return out;
}

VboMesh buildUnitBoxMesh() {
    VoxelBuilder vb;
    vb.add(0, 0, 0, 0xFFFFFF);
    return vb.build(1.0f, 1);
}

VboMesh buildUnitPlaneMesh() {
    VboMesh out;
    Vtx3D* buf = allocMeshVerts(6);
    if (!buf) return out;
    const float coords[6][3] = {
        {-0.5f, 0.0f, -0.5f},
        {-0.5f, 0.0f,  0.5f},
        { 0.5f, 0.0f,  0.5f},
        {-0.5f, 0.0f, -0.5f},
        { 0.5f, 0.0f,  0.5f},
        { 0.5f, 0.0f, -0.5f},
    };
    for (int i = 0; i < 6; i++) {
        buf[i].pos[0] = coords[i][0];
        buf[i].pos[1] = coords[i][1];
        buf[i].pos[2] = coords[i][2];
        buf[i].nrm[0] = 0.0f;
        buf[i].nrm[1] = 1.0f;
        buf[i].nrm[2] = 0.0f;
        buf[i].clr[0] = 1.0f;
        buf[i].clr[1] = 1.0f;
        buf[i].clr[2] = 1.0f;
        buf[i].clr[3] = 1.0f;
    }
    out.vbo = buf;
    out.vertexCount = 6;
    return out;
}

VboMesh buildUnitConeMesh(int segments) {
    VboMesh out;
    if (segments < 3) segments = 6;
    uint32_t vCount = (uint32_t)(segments * 6); // side + base
    Vtx3D* buf = allocMeshVerts(vCount);
    if (!buf) return out;
    uint32_t idx = 0;
    const float tau = 6.28318530718f;
    const float r = 0.5f;
    for (int i = 0; i < segments; i++) {
        float a0 = (i / (float)segments) * tau;
        float a1 = ((i + 1) / (float)segments) * tau;
        float x0 = cosf(a0) * r, z0 = sinf(a0) * r;
        float x1 = cosf(a1) * r, z1 = sinf(a1) * r;
        float am = 0.5f * (a0 + a1);
        float nx = cosf(am) * 0.894f, ny = 0.447f, nz = sinf(am) * 0.894f;

        // Side triangle (CCW outside)
        const float p[3][3] = {{0.0f, 0.5f, 0.0f}, {x1, -0.5f, z1}, {x0, -0.5f, z0}};
        for (int k = 0; k < 3; k++) {
            buf[idx].pos[0] = p[k][0];
            buf[idx].pos[1] = p[k][1];
            buf[idx].pos[2] = p[k][2];
            buf[idx].nrm[0] = nx;
            buf[idx].nrm[1] = ny;
            buf[idx].nrm[2] = nz;
            buf[idx].clr[0] = 1.0f;
            buf[idx].clr[1] = 1.0f;
            buf[idx].clr[2] = 1.0f;
            buf[idx].clr[3] = 1.0f;
            idx++;
        }
        // Bottom cap triangle
        const float b[3][3] = {{0.0f, -0.5f, 0.0f}, {x0, -0.5f, z0}, {x1, -0.5f, z1}};
        for (int k = 0; k < 3; k++) {
            buf[idx].pos[0] = b[k][0];
            buf[idx].pos[1] = b[k][1];
            buf[idx].pos[2] = b[k][2];
            buf[idx].nrm[0] = 0.0f;
            buf[idx].nrm[1] = -1.0f;
            buf[idx].nrm[2] = 0.0f;
            buf[idx].clr[0] = 0.85f;
            buf[idx].clr[1] = 0.85f;
            buf[idx].clr[2] = 0.85f;
            buf[idx].clr[3] = 1.0f;
            idx++;
        }
    }
    out.vbo = buf;
    out.vertexCount = idx;
    return out;
}
