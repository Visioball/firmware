#pragma once
#include "interfaces/ISoundEffect.h"
#include "dsp/DSP.h"

class Beep final : public ISoundEffect {
public:
    SoundEffectType type() const override { return SoundEffectType::Beep; }
    void update(const MotionState &) override {}
    void start() override { remainingSeconds = 0.12f; }
    void triggerHeartbeat(float) override { start(); }
    void render(float* output, int count, float sampleRate, float volume) override {
        DSP::renderBeep(phase, remainingSeconds, output, count, sampleRate, volume);
    }

private:
    float phase = 0.0f;
    float remainingSeconds = 0.0f;
};
