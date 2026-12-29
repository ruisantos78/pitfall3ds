#include "gfx_backend.hpp"
#include <GLES3/gl3.h>
#include <emscripten/html5.h>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

static const char* kVertSrc = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNrm;
layout(location = 2) in vec4 inClr;

uniform mat4 uProjection;
uniform mat4 uModelView;
uniform vec3 uLightVec;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;
uniform vec4 uTintColor;
uniform vec3 uFogColor;
uniform vec3 uFogParams; // x=fogStart, y=invFogRange, z=unlitFlag

out vec4 vColor;
out vec2 vUv;

void main() {
    vec4 viewPos = uModelView * vec4(inPos, 1.0);
    gl_Position = uProjection * viewPos;
    vUv = inPos.xz + 0.5;

    vec3 n = (uModelView * vec4(inNrm, 0.0)).xyz;
    float nLen = max(0.0001, length(n));
    n /= nLen;

    float ndl = max(0.0, dot(uLightVec, n));
    vec3 lit = uAmbientColor + uLightColor * ndl;
    lit = mix(lit, vec3(1.0), uFogParams.z);

    vec4 col = inClr * uTintColor;
    col.rgb *= lit;

    float dist = -viewPos.z;
    float fogFactor = clamp((dist - uFogParams.x) * uFogParams.y, 0.0, 1.0);
    col.rgb = mix(col.rgb, uFogColor, fogFactor);

    vColor = clamp(col, 0.0, 1.0);
}
)";

static const char* kFragSrc = R"(#version 300 es
precision mediump float;

in vec4 vColor;
in vec2 vUv;

uniform int uUseTex;
uniform sampler2D uTex;

out vec4 fragColor;

void main() {
    if (uUseTex != 0) {
        fragColor = vColor * texture(uTex, vUv);
    } else {
        fragColor = vColor;
    }
}
)";

static GLuint compileShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        printf("[WebGL2] Shader compile error: %s\n", log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint g_vao = 0;
static EMSCRIPTEN_WEBGL_CONTEXT_HANDLE g_ctx = 0;

static void uploadModelLibrary(GfxBackend& gfx, ModelLibrary& ml) {
    gfx.uploadMesh(ml.unitBox);
    gfx.uploadMesh(ml.unitPlane);
    gfx.uploadMesh(ml.unitCone);
    for (int c = 0; c < GCUT_COUNT; c++) {
        for (int p = 0; p < 2; p++) gfx.uploadMesh(ml.ground[c][p]);
    }
    gfx.uploadMesh(ml.tree);
    gfx.uploadMesh(ml.log);
    gfx.uploadMesh(ml.vine);
    gfx.uploadMesh(ml.brickWallMortar);
    gfx.uploadMesh(ml.brickWallBricks);
    gfx.uploadMesh(ml.crocBase);
    gfx.uploadMesh(ml.crocUpperJaw);
    gfx.uploadMesh(ml.fireBase);
    gfx.uploadMesh(ml.fireCore);
    gfx.uploadMesh(ml.fireMain);
    gfx.uploadMesh(ml.fireSide1);
    gfx.uploadMesh(ml.fireSide2);
    gfx.uploadMesh(ml.scorpion);
    gfx.uploadMesh(ml.snakeBody);
    gfx.uploadMesh(ml.snakeTongue);
    gfx.uploadMesh(ml.snakeTail);
    gfx.uploadMesh(ml.treasureMoney);
    gfx.uploadMesh(ml.treasureSilver);
    gfx.uploadMesh(ml.treasureGold);
    gfx.uploadMesh(ml.treasureDiamond);
    gfx.uploadMesh(ml.qsPitWalls);
    for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) {
        gfx.uploadMesh(ml.qsSegL[s]);
        gfx.uploadMesh(ml.qsSegR[s]);
    }
    gfx.uploadMesh(ml.armUpper);
    gfx.uploadMesh(ml.armForearmL);
    gfx.uploadMesh(ml.armForearmR);
}

static void deleteModelLibrary(GfxBackend& gfx, ModelLibrary& ml) {
    gfx.deleteMesh(ml.unitBox);
    gfx.deleteMesh(ml.unitPlane);
    gfx.deleteMesh(ml.unitCone);
    for (int c = 0; c < GCUT_COUNT; c++) {
        for (int p = 0; p < 2; p++) gfx.deleteMesh(ml.ground[c][p]);
    }
    gfx.deleteMesh(ml.tree);
    gfx.deleteMesh(ml.log);
    gfx.deleteMesh(ml.vine);
    gfx.deleteMesh(ml.brickWallMortar);
    gfx.deleteMesh(ml.brickWallBricks);
    gfx.deleteMesh(ml.crocBase);
    gfx.deleteMesh(ml.crocUpperJaw);
    gfx.deleteMesh(ml.fireBase);
    gfx.deleteMesh(ml.fireCore);
    gfx.deleteMesh(ml.fireMain);
    gfx.deleteMesh(ml.fireSide1);
    gfx.deleteMesh(ml.fireSide2);
    gfx.deleteMesh(ml.scorpion);
    gfx.deleteMesh(ml.snakeBody);
    gfx.deleteMesh(ml.snakeTongue);
    gfx.deleteMesh(ml.snakeTail);
    gfx.deleteMesh(ml.treasureMoney);
    gfx.deleteMesh(ml.treasureSilver);
    gfx.deleteMesh(ml.treasureGold);
    gfx.deleteMesh(ml.treasureDiamond);
    gfx.deleteMesh(ml.qsPitWalls);
    for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) {
        gfx.deleteMesh(ml.qsSegL[s]);
        gfx.deleteMesh(ml.qsSegR[s]);
    }
    gfx.deleteMesh(ml.armUpper);
    gfx.deleteMesh(ml.armForearmL);
    gfx.deleteMesh(ml.armForearmR);
}

} // namespace

bool GfxBackend::init(ModelLibrary& models) {
    m_models = &models;

    EmscriptenWebGLContextAttributes attrs;
    emscripten_webgl_init_context_attributes(&attrs);
    attrs.majorVersion = 2;
    attrs.minorVersion = 0;
    attrs.alpha = EM_FALSE;
    attrs.depth = EM_TRUE;
    attrs.stencil = EM_FALSE;
    attrs.antialias = EM_FALSE;
    attrs.preserveDrawingBuffer = EM_FALSE;
    attrs.enableExtensionsByDefault = EM_TRUE;

    g_ctx = emscripten_webgl_create_context("#webgl-canvas", &attrs);
    if (g_ctx <= 0) {
        printf("[WebGL2] Failed to create context (%ld)\n", (long)g_ctx);
        return false;
    }
    emscripten_webgl_make_context_current(g_ctx);

    GLuint vs = compileShader(GL_VERTEX_SHADER, kVertSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, kFragSrc);
    if (!vs || !fs) return false;

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512];
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        printf("[WebGL2] Program link error: %s\n", log);
        glDeleteProgram(prog);
        return false;
    }
    m_program = prog;
    glUseProgram(m_program);

    m_uProjection   = glGetUniformLocation(m_program, "uProjection");
    m_uModelView    = glGetUniformLocation(m_program, "uModelView");
    m_uLightVec     = glGetUniformLocation(m_program, "uLightVec");
    m_uLightColor   = glGetUniformLocation(m_program, "uLightColor");
    m_uAmbientColor = glGetUniformLocation(m_program, "uAmbientColor");
    m_uTintColor    = glGetUniformLocation(m_program, "uTintColor");
    m_uFogColor     = glGetUniformLocation(m_program, "uFogColor");
    m_uFogParams    = glGetUniformLocation(m_program, "uFogParams");
    m_uUseTex       = glGetUniformLocation(m_program, "uUseTex");
    m_uTexSampler   = glGetUniformLocation(m_program, "uTex");
    glUniform1i(m_uTexSampler, 0);
    glUniform1i(m_uUseTex, 0);

    glGenVertexArrays(1, &g_vao);
    glBindVertexArray(g_vao);

    // Procedural 64x64 diagonal yellow/black warning stripe texture for falling logs
    constexpr int TW = 64, TH = 64;
    std::vector<uint8_t> tex(TW * TH * 4);
    for (int y = 0; y < TH; y++) {
        for (int x = 0; x < TW; x++) {
            bool stripe = (((x + y) >> 3) & 1) == 0;
            size_t idx = (size_t)(y * TW + x) * 4;
            if (stripe) {
                tex[idx + 0] = 248;
                tex[idx + 1] = 216;
                tex[idx + 2] = 32;
                tex[idx + 3] = 255;
            } else {
                tex[idx + 0] = 20;
                tex[idx + 1] = 20;
                tex[idx + 2] = 20;
                tex[idx + 3] = 255;
            }
        }
    }
    GLuint tid = 0;
    glGenTextures(1, &tid);
    glBindTexture(GL_TEXTURE_2D, tid);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TW, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    m_warningTex = tid;
    m_hasTex = true;

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uploadModelLibrary(*this, models);
    return true;
}

void GfxBackend::shutdown(ModelLibrary& models) {
    deleteModelLibrary(*this, models);
    if (m_hasTex) {
        GLuint tid = m_warningTex;
        glDeleteTextures(1, &tid);
        m_warningTex = 0;
        m_hasTex = false;
    }
    if (g_vao) {
        glDeleteVertexArrays(1, &g_vao);
        g_vao = 0;
    }
    if (m_program) {
        glDeleteProgram(m_program);
        m_program = 0;
    }
    if (g_ctx > 0) {
        emscripten_webgl_destroy_context(g_ctx);
        g_ctx = 0;
    }
    m_models = nullptr;
}

bool GfxBackend::uploadMesh(VboMesh& mesh) {
    if (!mesh.vbo || mesh.vertexCount == 0) return false;
    GLuint id = 0;
    glGenBuffers(1, &id);
    glBindBuffer(GL_ARRAY_BUFFER, id);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertexCount * sizeof(Vtx3D), mesh.vbo, GL_STATIC_DRAW);
    mesh.gpuHandle = (uint32_t)id;
    return id != 0;
}

void GfxBackend::deleteMesh(VboMesh& mesh) {
    if (mesh.gpuHandle != 0) {
        GLuint id = (GLuint)mesh.gpuHandle;
        glDeleteBuffers(1, &id);
        mesh.gpuHandle = 0;
    }
}

void GfxBackend::beginFrame(int width, int height, float r, float g, float b) {
    glViewport(0, 0, width, height);
    glClearColor(r, g, b, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(m_program);
    glBindVertexArray(g_vao);
    glUniform1i(m_uUseTex, 0);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    m_boundGpuHandle = 0;
}

void GfxBackend::setProjection(float fovDeg, float aspect, float nearZ, float farZ, float eyeIod) {
    (void)eyeIod;
    GfxMtx proj;
    gfxMtxPerspective(proj, fovDeg, aspect, nearZ, farZ);
    glUniformMatrix4fv(m_uProjection, 1, GL_FALSE, proj.m);
}

void GfxBackend::setLighting(float lx, float ly, float lz,
                             float lr, float lg, float lb,
                             float ar, float ag, float ab,
                             float fr, float fg, float fb) {
    glUniform3f(m_uLightVec, lx, ly, lz);
    glUniform3f(m_uLightColor, lr, lg, lb);
    glUniform3f(m_uAmbientColor, ar, ag, ab);
    glUniform3f(m_uFogColor, fr, fg, fb);
}

void GfxBackend::setDepthTest(bool enabled, bool writeDepth) {
    if (enabled) glEnable(GL_DEPTH_TEST);
    else         glDisable(GL_DEPTH_TEST);
    glDepthMask(writeDepth ? GL_TRUE : GL_FALSE);
}

static void bindGpuBuffer(uint32_t handle, uint32_t& bound) {
    if (bound == handle) return;
    glBindBuffer(GL_ARRAY_BUFFER, (GLuint)handle);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx3D), (const void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx3D), (const void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vtx3D), (const void*)(6 * sizeof(float)));
    bound = handle;
}

void GfxBackend::drawMesh(const VboMesh& mesh, const GfxMtx& mv,
                          float tintR, float tintG, float tintB, float tintA,
                          bool unlit) {
    if (mesh.gpuHandle == 0 || mesh.vertexCount == 0) return;
    bindGpuBuffer(mesh.gpuHandle, m_boundGpuHandle);
    glUniformMatrix4fv(m_uModelView, 1, GL_FALSE, mv.m);
    glUniform4f(m_uTintColor, tintR * m_fadeMult, tintG * m_fadeMult, tintB * m_fadeMult, tintA);
    glUniform3f(m_uFogParams, 26.0f, 1.0f / 68.0f, unlit ? 1.0f : 0.0f);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)mesh.vertexCount);
}

void GfxBackend::drawTexturedPlane(const GfxMtx& mv, float tintA) {
    if (!m_hasTex || m_models->unitPlane.gpuHandle == 0) return;
    bindGpuBuffer(m_models->unitPlane.gpuHandle, m_boundGpuHandle);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)m_warningTex);
    glUniform1i(m_uUseTex, 1);
    glDepthMask(GL_FALSE);

    glUniformMatrix4fv(m_uModelView, 1, GL_FALSE, mv.m);
    glUniform4f(m_uTintColor, m_fadeMult, m_fadeMult, m_fadeMult, tintA);
    glUniform3f(m_uFogParams, 26.0f, 1.0f / 68.0f, 1.0f);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m_models->unitPlane.vertexCount);

    glUniform1i(m_uUseTex, 0);
    glDepthMask(GL_TRUE);
}
