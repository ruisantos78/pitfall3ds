#include "audio.hpp"
#include <cmath>
#include <cstring>
#include <vector>

namespace {

enum WaveKind { WAVE_SQUARE, WAVE_TRIANGLE, WAVE_SAW, WAVE_NOISE };

struct NoteStep {
    float f0;
    float f1;
    float dur;
    float vol;
    WaveKind wave;
};

static uint32_t g_noiseSeed = 0xCAFEBABEu;
static inline float nextNoise() {
    uint32_t x = g_noiseSeed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_noiseSeed = x;
    return ((x & 0xFFFF) / 32768.0f) - 1.0f;
}

static void synthSequence(SfxBuffer& out, const NoteStep* steps, int count, int sampleRate) {
    uint32_t total = 0;
    for (int i = 0; i < count; i++) total += (uint32_t)(steps[i].dur * sampleRate);
    if (total == 0) return;

    int16_t* pcm = (int16_t*)linearAlloc(total * sizeof(int16_t));
    if (!pcm) return;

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
                case WAVE_NOISE:    v = nextNoise(); break;
            }
            float env = 1.0f;
            if (k < 40) env = k / 40.0f;
            else if (n - k < 160) env = (n - k) / 160.0f;

            float sample = v * s.vol * env * 14000.0f;
            if (sample > 32767.0f) sample = 32767.0f;
            if (sample < -32768.0f) sample = -32768.0f;
            pcm[cursor] = (int16_t)sample;
        }
    }

    DSP_FlushDataCache(pcm, total * sizeof(int16_t));
    out.pcm = pcm;
    out.sampleCount = total;
    memset(&out.waveBuf, 0, sizeof(out.waveBuf));
    out.waveBuf.data_vaddr = pcm;
    out.waveBuf.nsamples = total;
    out.waveBuf.looping = false;
    out.waveBuf.status = NDSP_WBUF_DONE;
}

} // namespace

bool AudioSystem::init() {
    if (R_FAILED(ndspInit())) {
        m_ready = false;
        return false;
    }
    m_ready = true;
    ndspSetOutputMode(NDSP_OUTPUT_MONO);
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
        ndspChnReset(ch);
        ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
        ndspChnSetRate(ch, (float)SAMPLE_RATE);
        ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM16);
    }

    // 8-bit TIA style sound effects matching pitfall3d/src/audio.js
    {
        const NoteStep s[] = {
            {300,300,0.05f,0.75f,WAVE_SQUARE}, {420,420,0.05f,0.75f,WAVE_SQUARE},
            {525,525,0.05f,0.75f,WAVE_SQUARE}, {700,700,0.07f,0.75f,WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_JUMP], s, 4, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {
            {100,100,0.35f,0.65f,WAVE_SQUARE},
            {175,175,0.10f,0.65f,WAVE_SQUARE}, {210,210,0.10f,0.65f,WAVE_SQUARE},
            {175,175,0.10f,0.65f,WAVE_SQUARE}, {210,210,0.10f,0.65f,WAVE_SQUARE},
            {175,175,0.10f,0.65f,WAVE_SQUARE}, {210,210,0.10f,0.65f,WAVE_SQUARE},
            {210,210,0.05f,0.65f,WAVE_SQUARE}, {175,175,0.05f,0.65f,WAVE_SQUARE},
            {175,175,0.35f,0.65f,WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_TARZAN], s, 10, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {
            {0,0,0.09f,0.6f,WAVE_NOISE},
            {140,140,0.06f,0.65f,WAVE_SQUARE}, {175,175,0.06f,0.65f,WAVE_SQUARE},
            {210,210,0.18f,0.65f,WAVE_SQUARE}, {175,175,0.08f,0.65f,WAVE_SQUARE},
            {210,210,0.18f,0.65f,WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_TREASURE], s, 6, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {
            {700,700,0.05f,0.75f,WAVE_SQUARE}, {400,400,0.05f,0.75f,WAVE_SQUARE},
            {300,300,0.05f,0.75f,WAVE_SQUARE}, {150,150,0.10f,0.75f,WAVE_SQUARE},
            {80,80,0.14f,0.75f,WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_TRIP], s, 5, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {
            {800,80,0.10f,0.85f,WAVE_SQUARE},
            {0,0,0.12f,0.65f,WAVE_NOISE},
        };
        synthSequence(m_sfx[SFX_CHOMP], s, 2, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{450,80,0.08f,0.65f,WAVE_TRIANGLE}};
        synthSequence(m_sfx[SFX_CROC_SNAP], s, 1, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {
            {140,140,0.38f,0.75f,WAVE_SQUARE}, {80,80,0.35f,0.75f,WAVE_SQUARE},
            {140,140,0.28f,0.75f,WAVE_SQUARE}, {100,100,0.50f,0.75f,WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_LIFE_LOST], s, 4, SAMPLE_RATE);
        synthSequence(m_sfx[SFX_GAME_OVER], s, 4, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {
            {80,80,0.20f,0.80f,WAVE_SQUARE}, {140,140,0.20f,0.80f,WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_SINK], s, 2, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{900,150,0.65f,0.55f,WAVE_SQUARE}};
        synthSequence(m_sfx[SFX_HOLE_FALL], s, 1, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{65,35,0.28f,0.55f,WAVE_SAW}};
        synthSequence(m_sfx[SFX_QS_RUMBLE], s, 1, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{120,45,0.12f,0.70f,WAVE_TRIANGLE}};
        synthSequence(m_sfx[SFX_GROUND_THUD], s, 1, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{190,85,0.07f,0.60f,WAVE_TRIANGLE}};
        synthSequence(m_sfx[SFX_WOOD_KNOCK], s, 1, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{880,880,0.09f,0.55f,WAVE_SQUARE}};
        synthSequence(m_sfx[SFX_JUMP_CUE], s, 1, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{160,70,0.06f,0.65f,WAVE_TRIANGLE}};
        synthSequence(m_sfx[SFX_STEP], s, 1, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{350,180,0.14f,0.65f,WAVE_TRIANGLE}};
        synthSequence(m_sfx[SFX_RELEASE], s, 1, SAMPLE_RATE);
    }

    return true;
}

void AudioSystem::shutdown() {
    if (m_ready) {
        ndspExit();
        m_ready = false;
    }
    for (auto& s : m_sfx) {
        if (s.pcm) {
            linearFree(s.pcm);
            s.pcm = nullptr;
            s.sampleCount = 0;
        }
    }
}

void AudioSystem::play(SfxId id, float volume) {
    if (!m_ready || !m_enabled || id >= SFX_COUNT) return;
    SfxBuffer& buf = m_sfx[id];
    if (!buf.pcm || buf.sampleCount == 0) return;

    int ch = m_nextChannel;
    m_nextChannel = (m_nextChannel + 1) % NUM_CHANNELS;

    float mix[12] = {0};
    mix[0] = volume;
    mix[1] = volume;
    ndspChnWaveBufClear(ch);
    ndspChnSetMix(ch, mix);
    buf.waveBuf.status = NDSP_WBUF_DONE;
    ndspChnWaveBufAdd(ch, &buf.waveBuf);
}

void AudioSystem::playWoodKnock(float vol) {
    u64 now = osGetTime();
    if (now - m_lastKnockMs < 70) return;
    m_lastKnockMs = now;
    play(SFX_WOOD_KNOCK, vol);
}
