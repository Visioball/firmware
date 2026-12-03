#include "DSP.h"
#include <cmath>

void DSP::renderSynth(float &phase, float frequency, float *output, int count,
                      float sampleRate, float volume) {
    const float phaseStep = frequency / sampleRate;
    constexpr float GAIN = 0.15f;
    for (int i = 0; i < count; ++i) {
        output[i] = (1.0f - 4.0f * std::fabs(phase - 0.5f)) * volume * GAIN;
        phase += phaseStep;
        if (phase >= 1.0f) phase -= 1.0f;
    }
}

void DSP::renderBeep(float &phase, float &remainingSeconds, float *output, int count,
                     float sampleRate, float volume) {
    constexpr float FULL_CYCLE = 6.28318530718f;
    for (int i = 0; i < count && remainingSeconds > 0.0f; ++i) {
        output[i] = std::sin(phase * FULL_CYCLE) * volume * 0.15f;
        phase += 440.0f / sampleRate;
        phase -= std::floor(phase);
        remainingSeconds -= 1.0f / sampleRate;
    }
}

void DSP::toPcm(const float *input, int16_t *output, int count, float gain,
                int &peak, int64_t &sum) {
    peak = 0;
    sum = 0;
    for (int i = 0; i < count; ++i) {
        output[i] = static_cast<int16_t>(constrain(input[i] * gain * 32767.0f,
                                                    -32768.0f, 32767.0f));
        const int magnitude = std::abs(static_cast<int>(output[i]));
        if (magnitude > peak) peak = magnitude;
        sum += magnitude;
    }
}
