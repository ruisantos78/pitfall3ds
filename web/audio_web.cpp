#include "audio.hpp"
#include "audio_synth.hpp"
#include <emscripten/emscripten.h>
#include <vector>

EM_JS(void, webAudioInit, (int count), {
    if (!window._pfAudio) {
        window._pfAudio = { ctx: null, bufs: new Array(count).fill(null) };
    }
    const ensure = () => {
        const AC = window.AudioContext || window.webkitAudioContext;
        if (!AC) return;
        if (!window._pfAudio.ctx) window._pfAudio.ctx = new AC();
        if (window._pfAudio.ctx.state === 'suspended') window._pfAudio.ctx.resume().catch(() => {});
    };
    if (!window._pfAudioUnlockBound) {
        window._pfAudioUnlockBound = true;
        ['pointerdown', 'keydown', 'touchstart', 'mousedown'].forEach((ev) => {
            window.addEventListener(ev, ensure, { passive: true });
        });
    }
});

EM_JS(void, webAudioUpload, (int id, const int16_t* pcmPtr, int sampleCount, int sampleRate), {
    window._pfAudioPending = window._pfAudioPending || [];
    const data = new Float32Array(sampleCount);
    const heap = HEAP16;
    const off = pcmPtr >> 1;
    for (let i = 0; i < sampleCount; i++) {
        data[i] = heap[off + i] / 32768.0;
    }
    window._pfAudioPending[id] = { data, sampleRate };
});

EM_JS(void, webAudioPlay, (int id, float volume), {
    const a = window._pfAudio;
    if (!a) return;
    if (!a.ctx) {
        const AC = window.AudioContext || window.webkitAudioContext;
        if (!AC) return;
        a.ctx = new AC();
    }
    if (a.ctx.state === 'suspended') a.ctx.resume().catch(() => {});
    if (!a.bufs[id] && window._pfAudioPending && window._pfAudioPending[id]) {
        const p = window._pfAudioPending[id];
        const buf = a.ctx.createBuffer(1, p.data.length, p.sampleRate);
        buf.getChannelData(0).set(p.data);
        a.bufs[id] = buf;
    }
    const buf = a.bufs[id];
    if (!buf) return;
    const src = a.ctx.createBufferSource();
    src.buffer = buf;
    const gain = a.ctx.createGain();
    gain.gain.value = Math.max(0, Math.min(1, volume));
    src.connect(gain);
    gain.connect(a.ctx.destination);
    src.start();
});

namespace {
static uint32_t g_noiseSeed = 0xCAFEBABEu;
}

bool AudioSystem::init() {
    webAudioInit(SFX_COUNT);
    std::vector<int16_t> pcm;
    for (int i = 0; i < SFX_COUNT; i++) {
        AudioSynth::synthSfxPcm((SfxId)i, SAMPLE_RATE, pcm, g_noiseSeed);
        if (!pcm.empty()) {
            webAudioUpload(i, pcm.data(), (int)pcm.size(), SAMPLE_RATE);
            m_sfx[i].sampleCount = (uint32_t)pcm.size();
        }
    }
    m_ready = true;
    return true;
}

void AudioSystem::shutdown() {
    m_ready = false;
}

void AudioSystem::play(SfxId id, float volume) {
    if (!m_ready || !m_enabled || id >= SFX_COUNT) return;
    webAudioPlay((int)id, volume);
}

void AudioSystem::playWoodKnock(float vol) {
    uint64_t now = (uint64_t)emscripten_get_now();
    if (now - m_lastKnockMs < 70) return;
    m_lastKnockMs = now;
    play(SFX_WOOD_KNOCK, vol);
}
