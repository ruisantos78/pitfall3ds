#pragma once
#include <cstdint>
#include <cmath>
#include <vector>
#include "audio.hpp"

// Shared procedural Atari TIA-style synthesizer used by both 3DS NDSP and Web Audio.
namespace AudioSynth {

enum WaveKind : uint8_t { WAVE_SQUARE, WAVE_TRIANGLE, WAVE_SAW, WAVE_NOISE };

struct NoteStep {
    float f0;
    float f1;
    float dur;
    float vol;
    WaveKind wave;
};

static inline float nextNoise(uint32_t& seed) {
    uint32_t x = seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    seed = x;
    return ((x & 0xFFFFu) / 32768.0f) - 1.0f;
}

static inline void renderSequence(std::vector<int16_t>& out, const NoteStep* steps,
                                  int count, int sampleRate, uint32_t& noiseSeed) {
    uint32_t total = 0;
    for (int i = 0; i < count; i++) total += (uint32_t)(steps[i].dur * sampleRate);
    out.assign(total, 0);
    if (total == 0) return;

    uint32_t cursor = 0;
    float phase = 0.0f;
    for (int i = 0; i < count; i++) {
        const NoteStep& s = steps[i];
        uint32_t n = (uint32_t)(s.dur * sampleRate);
        for (uint32_t k = 0; k < n && cursor < total; k++, cursor++) {
            float u = (n > 1) ? (k / (float)(n - 1)) : 0.0f;
            float freq = s.f0 + (s.f1 - s.f0) * u;
            phase += freq / (float)sampleRate;
            float frac = phase - floorf(phase);

            float v = 0.0f;
            switch (s.wave) {
                case WAVE_SQUARE:   v = (frac < 0.5f) ? 1.0f : -1.0f; break;
                case WAVE_TRIANGLE: v = (frac < 0.5f) ? (frac * 4.0f - 1.0f) : (3.0f - frac * 4.0f); break;
                case WAVE_SAW:      v = frac * 2.0f - 1.0f; break;
                case WAVE_NOISE:    v = nextNoise(noiseSeed); break;
            }
            float env = 1.0f;
            if (k < 40) env = k / 40.0f;
            else if (n - k < 160) env = (n - k) / 160.0f;

            float sample = v * s.vol * env * 14000.0f;
            if (sample > 32767.0f) sample = 32767.0f;
            if (sample < -32768.0f) sample = -32768.0f;
            out[cursor] = (int16_t)sample;
        }
    }
}

static inline void synthSfxPcm(SfxId id, int sampleRate, std::vector<int16_t>& out, uint32_t& noiseSeed) {
    switch (id) {
        case SFX_JUMP: {
            const NoteStep s[] = {
                {300,300,0.05f,0.75f,WAVE_SQUARE}, {420,420,0.05f,0.75f,WAVE_SQUARE},
                {525,525,0.05f,0.75f,WAVE_SQUARE}, {700,700,0.07f,0.75f,WAVE_SQUARE},
            };
            renderSequence(out, s, 4, sampleRate, noiseSeed);
            break;
        }
        case SFX_TARZAN: {
            const NoteStep s[] = {
                {100,100,0.35f,0.65f,WAVE_SQUARE},
                {175,175,0.10f,0.65f,WAVE_SQUARE}, {210,210,0.10f,0.65f,WAVE_SQUARE},
                {175,175,0.10f,0.65f,WAVE_SQUARE}, {210,210,0.10f,0.65f,WAVE_SQUARE},
                {175,175,0.10f,0.65f,WAVE_SQUARE}, {210,210,0.10f,0.65f,WAVE_SQUARE},
                {210,210,0.05f,0.65f,WAVE_SQUARE}, {175,175,0.05f,0.65f,WAVE_SQUARE},
                {175,175,0.35f,0.65f,WAVE_SQUARE},
            };
            renderSequence(out, s, 10, sampleRate, noiseSeed);
            break;
        }
        case SFX_TREASURE: {
            const NoteStep s[] = {
                {0,0,0.09f,0.6f,WAVE_NOISE},
                {140,140,0.06f,0.65f,WAVE_SQUARE}, {175,175,0.06f,0.65f,WAVE_SQUARE},
                {210,210,0.18f,0.65f,WAVE_SQUARE}, {175,175,0.08f,0.65f,WAVE_SQUARE},
                {210,210,0.18f,0.65f,WAVE_SQUARE},
            };
            renderSequence(out, s, 6, sampleRate, noiseSeed);
            break;
        }
        case SFX_TRIP: {
            const NoteStep s[] = {
                {700,700,0.05f,0.75f,WAVE_SQUARE}, {400,400,0.05f,0.75f,WAVE_SQUARE},
                {300,300,0.05f,0.75f,WAVE_SQUARE}, {150,150,0.10f,0.75f,WAVE_SQUARE},
                {80,80,0.14f,0.75f,WAVE_SQUARE},
            };
            renderSequence(out, s, 5, sampleRate, noiseSeed);
            break;
        }
        case SFX_CHOMP: {
            const NoteStep s[] = {
                {800,80,0.10f,0.85f,WAVE_SQUARE},
                {0,0,0.12f,0.65f,WAVE_NOISE},
            };
            renderSequence(out, s, 2, sampleRate, noiseSeed);
            break;
        }
        case SFX_CROC_SNAP: {
            const NoteStep s[] = {{450,80,0.08f,0.65f,WAVE_TRIANGLE}};
            renderSequence(out, s, 1, sampleRate, noiseSeed);
            break;
        }
        case SFX_LIFE_LOST:
        case SFX_GAME_OVER: {
            const NoteStep s[] = {
                {140,140,0.38f,0.75f,WAVE_SQUARE}, {80,80,0.35f,0.75f,WAVE_SQUARE},
                {140,140,0.28f,0.75f,WAVE_SQUARE}, {100,100,0.50f,0.75f,WAVE_SQUARE},
            };
            renderSequence(out, s, 4, sampleRate, noiseSeed);
            break;
        }
        case SFX_SINK: {
            const NoteStep s[] = {
                {80,80,0.20f,0.80f,WAVE_SQUARE}, {140,140,0.20f,0.80f,WAVE_SQUARE},
            };
            renderSequence(out, s, 2, sampleRate, noiseSeed);
            break;
        }
        case SFX_HOLE_FALL: {
            const NoteStep s[] = {{900,150,0.65f,0.55f,WAVE_SQUARE}};
            renderSequence(out, s, 1, sampleRate, noiseSeed);
            break;
        }
        case SFX_QS_RUMBLE: {
            const NoteStep s[] = {{65,35,0.28f,0.55f,WAVE_SAW}};
            renderSequence(out, s, 1, sampleRate, noiseSeed);
            break;
        }
        case SFX_GROUND_THUD: {
            const NoteStep s[] = {{120,45,0.12f,0.70f,WAVE_TRIANGLE}};
            renderSequence(out, s, 1, sampleRate, noiseSeed);
            break;
        }
        case SFX_WOOD_KNOCK: {
            const NoteStep s[] = {{190,85,0.07f,0.60f,WAVE_TRIANGLE}};
            renderSequence(out, s, 1, sampleRate, noiseSeed);
            break;
        }
        case SFX_JUMP_CUE: {
            const NoteStep s[] = {{880,880,0.09f,0.55f,WAVE_SQUARE}};
            renderSequence(out, s, 1, sampleRate, noiseSeed);
            break;
        }
        case SFX_STEP: {
            const NoteStep s[] = {{160,70,0.06f,0.65f,WAVE_TRIANGLE}};
            renderSequence(out, s, 1, sampleRate, noiseSeed);
            break;
        }
        case SFX_RELEASE: {
            const NoteStep s[] = {{350,180,0.14f,0.65f,WAVE_TRIANGLE}};
            renderSequence(out, s, 1, sampleRate, noiseSeed);
            break;
        }
        default:
            out.clear();
            break;
    }
}

} // namespace AudioSynth
