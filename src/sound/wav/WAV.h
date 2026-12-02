#pragma once
#include "../dsp/DSP.h"
#include "WavSource.h"
#include "interfaces/ISoundEffect.h"

class WAV final : public ISoundEffect {
public:
    SoundEffectType type() const override { return SoundEffectType::WAV; }
    static constexpr int MAX_TRACKS = 8;
    int scanFiles();
    int count() const { return trackCount; }
    const char* name(int index) const;
    const char* path(int index) const;
    bool initialize(const char* wavPath, float outputRate = 0.0f);
    void restart(float outputRate);
    void unload() { source.freeBuffer(); }
    void start() override;
    void update(const MotionState &motion) override;
    void render(float* output, int sampleCount, float sampleRate, float volume) override;

    float sampleRate() const;
    const char* storageType() const;
    const char* loadLog() const;

private:
    WavSource source;
    DSP::SampleVoice voice;
    float playbackSpeed = 1.0f;
    int trackCount = 0;
    char trackPaths[MAX_TRACKS][64]{};
    char trackNames[MAX_TRACKS][64]{};
};