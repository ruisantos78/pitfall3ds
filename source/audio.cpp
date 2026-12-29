#include "audio.hpp"
#include "audio_synth.hpp"
#include <cstring>
#include <vector>

namespace {

static uint32_t g_noiseSeed = 0xCAFEBABEu;

static void uploadSfxBuffer(SfxBuffer& out, const std::vector<int16_t>& samples) {
    if (samples.empty()) return;
    uint32_t total = (uint32_t)samples.size();
    int16_t* pcm = (int16_t*)linearAlloc(total * sizeof(int16_t));
    if (!pcm) return;

    memcpy(pcm, samples.data(), total * sizeof(int16_t));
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

    std::vector<int16_t> pcm;
    for (int i = 0; i < SFX_COUNT; i++) {
        AudioSynth::synthSfxPcm((SfxId)i, SAMPLE_RATE, pcm, g_noiseSeed);
        uploadSfxBuffer(m_sfx[i], pcm);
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
    uint64_t now = osGetTime();
    if (now - m_lastKnockMs < 70) return;
    m_lastKnockMs = now;
    play(SFX_WOOD_KNOCK, vol);
}
