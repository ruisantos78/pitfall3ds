#pragma once
#include <cmath>
#include <cstring>

#ifdef __3DS__
#include <citro3d.h>

using GfxMtx = C3D_Mtx;

static inline void gfxMtxIdentity(GfxMtx& m)                      { Mtx_Identity(&m); }
static inline void gfxMtxCopy(GfxMtx& dst, const GfxMtx& src)     { Mtx_Copy(&dst, &src); }
static inline void gfxMtxTranslate(GfxMtx& m, float x, float y, float z) { Mtx_Translate(&m, x, y, z, true); }
static inline void gfxMtxRotateX(GfxMtx& m, float rad)            { Mtx_RotateX(&m, rad, true); }
static inline void gfxMtxRotateY(GfxMtx& m, float rad)            { Mtx_RotateY(&m, rad, true); }
static inline void gfxMtxRotateZ(GfxMtx& m, float rad)            { Mtx_RotateZ(&m, rad, true); }
static inline void gfxMtxScale(GfxMtx& m, float x, float y, float z) { Mtx_Scale(&m, x, y, z); }

#else

// Column-major 4x4 matrix matching OpenGL / WebGL2 / citro3d right-handed post-multiply conventions.
struct GfxMtx {
    float m[16];
};

static inline void gfxMtxIdentity(GfxMtx& out) {
    memset(out.m, 0, sizeof(out.m));
    out.m[0] = out.m[5] = out.m[10] = out.m[15] = 1.0f;
}

static inline void gfxMtxCopy(GfxMtx& dst, const GfxMtx& src) {
    memcpy(dst.m, src.m, sizeof(dst.m));
}

static inline void gfxMtxMultiply(GfxMtx& dst, const GfxMtx& a, const GfxMtx& b) {
    GfxMtx r;
    for (int col = 0; col < 4; col++) {
        for (int row = 0; row < 4; row++) {
            r.m[col * 4 + row] =
                a.m[0 * 4 + row] * b.m[col * 4 + 0] +
                a.m[1 * 4 + row] * b.m[col * 4 + 1] +
                a.m[2 * 4 + row] * b.m[col * 4 + 2] +
                a.m[3 * 4 + row] * b.m[col * 4 + 3];
        }
    }
    dst = r;
}

static inline void gfxMtxTranslate(GfxMtx& m, float x, float y, float z) {
    GfxMtx t;
    gfxMtxIdentity(t);
    t.m[12] = x;
    t.m[13] = y;
    t.m[14] = z;
    gfxMtxMultiply(m, m, t);
}

static inline void gfxMtxRotateX(GfxMtx& m, float rad) {
    float c = cosf(rad), s = sinf(rad);
    GfxMtx r;
    gfxMtxIdentity(r);
    r.m[5]  =  c; r.m[6]  = s;
    r.m[9]  = -s; r.m[10] = c;
    gfxMtxMultiply(m, m, r);
}

static inline void gfxMtxRotateY(GfxMtx& m, float rad) {
    float c = cosf(rad), s = sinf(rad);
    GfxMtx r;
    gfxMtxIdentity(r);
    r.m[0] = c; r.m[2]  = -s;
    r.m[8] = s; r.m[10] =  c;
    gfxMtxMultiply(m, m, r);
}

static inline void gfxMtxRotateZ(GfxMtx& m, float rad) {
    float c = cosf(rad), s = sinf(rad);
    GfxMtx r;
    gfxMtxIdentity(r);
    r.m[0] =  c; r.m[1] = s;
    r.m[4] = -s; r.m[5] = c;
    gfxMtxMultiply(m, m, r);
}

static inline void gfxMtxScale(GfxMtx& m, float x, float y, float z) {
    m.m[0]  *= x; m.m[1]  *= x; m.m[2]  *= x; m.m[3]  *= x;
    m.m[4]  *= y; m.m[5]  *= y; m.m[6]  *= y; m.m[7]  *= y;
    m.m[8]  *= z; m.m[9]  *= z; m.m[10] *= z; m.m[11] *= z;
}

static inline void gfxMtxPerspective(GfxMtx& out, float fovDeg, float aspect, float nearZ, float farZ) {
    memset(out.m, 0, sizeof(out.m));
    float rad = fovDeg * (3.14159265358979f / 180.0f);
    float f = 1.0f / tanf(rad * 0.5f);
    out.m[0]  = f / (aspect > 0.001f ? aspect : 1.0f);
    out.m[5]  = f;
    out.m[10] = -(farZ + nearZ) / (farZ - nearZ);
    out.m[11] = -1.0f;
    out.m[14] = -(2.0f * farZ * nearZ) / (farZ - nearZ);
}

#endif

static inline GfxMtx gfxMakeBoxMV(const GfxMtx& view, float x, float y, float z,
                                  float sx, float sy, float sz,
                                  float rx = 0.0f, float ry = 0.0f, float rz = 0.0f) {
    GfxMtx mv;
    gfxMtxCopy(mv, view);
    gfxMtxTranslate(mv, x, y, z);
    if (ry != 0.0f) gfxMtxRotateY(mv, ry);
    if (rx != 0.0f) gfxMtxRotateX(mv, rx);
    if (rz != 0.0f) gfxMtxRotateZ(mv, rz);
    gfxMtxScale(mv, sx, sy, sz);
    return mv;
}
