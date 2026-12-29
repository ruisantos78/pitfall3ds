#pragma once
#ifdef __3DS__
#include <3ds.h>
#endif
#include <cstdint>

enum SfxId : uint8_t {
    SFX_JUMP = 0,
    SFX_TARZAN,
    SFX_TREASURE,
    SFX_TRIP,
    SFX_CHOMP,
    SFX_CROC_SNAP,
    SFX_LIFE_LOST,
    SFX_GAME_OVER,
    SFX_SINK,
    SFX_HOLE_FALL,
    SFX_QS_RUMBLE,
    SFX_GROUND_THUD,
    SFX_WOOD_KNOCK,
    SFX_JUMP_CUE,
    SFX_STEP,
    SFX_RELEASE,
    SFX_COUNT
};

struct SfxBuffer {
    int16_t* pcm = nullptr;
    uint32_t sampleCount = 0;
#ifdef __3DS__
    ndspWaveBuf waveBuf;
#endif
};

class AudioSystem {
public:
    bool init();
    void shutdown();
    void setEnabled(bool en) { m_enabled = en; }
    bool isEnabled() const   { return m_enabled; }
    bool isReady() const     { return m_ready; }

    void play(SfxId id, float volume = 1.0f);
    void playJump()            { play(SFX_JUMP); }
    void playTarzanYell()      { play(SFX_TARZAN); }
    void playTreasure()        { play(SFX_TREASURE); }
    void playTrip()            { play(SFX_TRIP); }
    void playChomp()           { play(SFX_CHOMP); }
    void playCrocSnap()        { play(SFX_CROC_SNAP); }
    void playLifeLost()        { play(SFX_LIFE_LOST); }
    void playGameOver()        { play(SFX_GAME_OVER); }
    void playSink()            { play(SFX_SINK); }
    void playHoleFall()        { play(SFX_HOLE_FALL); }
    void playQuicksandRumble() { play(SFX_QS_RUMBLE); }
    void playGroundThud()      { play(SFX_GROUND_THUD); }
    void playWoodKnock(float vol = 0.7f);
    void playJumpCue()         { play(SFX_JUMP_CUE); }
    void playStep()            { play(SFX_STEP, 0.85f); }
    void playRelease()         { play(SFX_RELEASE); }

private:
    static constexpr int SAMPLE_RATE = 22050;
    static constexpr int NUM_CHANNELS = 8;

    bool m_ready = false;
    bool m_enabled = true;
#ifdef __3DS__
    int  m_nextChannel = 0;
#endif
    uint64_t m_lastKnockMs = 0;
    SfxBuffer m_sfx[SFX_COUNT];
};
