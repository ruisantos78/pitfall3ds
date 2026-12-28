#pragma once
#include <cstdint>
#include <vector>
#include "types.hpp"

// Interleaved vertex format stored in linearAlloc RAM for PICA200 VBOs.
// Size = 40 bytes (10 floats).
struct Vtx3D {
    float pos[3];
    float nrm[3];
    float clr[4];
};

struct VboMesh {
    Vtx3D* vbo = nullptr;
    uint32_t vertexCount = 0;

    bool valid() const { return vbo != nullptr && vertexCount > 0; }
    void destroy();
};

struct VoxelCell {
    int16_t x, y, z;
    uint32_t rgb;
};

// Lightweight temporary voxel mesh builder used ONLY during initialization.
class VoxelBuilder {
public:
    void clear();
    void add(int x, int y, int z, uint32_t rgb);
    void addBox(int x0, int y0, int z0, int x1, int y1, int z1, uint32_t rgb);
    // Builds a face-culled VBO in linear RAM.
    // centerMode: 0 = no centering, 1 = center XYZ, 2 = center XZ & align bottom Y to 0.
    VboMesh build(float voxelSize, int centerMode);

private:
    std::vector<VoxelCell> m_cells;
};

// Helper builders for simple non-voxel primitives in linear RAM.
VboMesh buildUnitBoxMesh();   // Centered 1x1x1 cube, white vertex colors
VboMesh buildUnitPlaneMesh(); // Centered 1x1 plane on XZ (normal +Y), white vertex colors
VboMesh buildUnitConeMesh(int segments); // Centered base at y=-0.5, apex at y=+0.5, radius 0.5
