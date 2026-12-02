#include "Synth.h"
#include "motion/Motion.h"
#include "../dsp/DSP.h"
#include <Arduino.h>
#include <math.h>

void Synth::update(const MotionState &motion) {
    toneFrequency = 250.0f + motion.angularLevel * 350.0f;
}

void Synth::render(float* output, int sampleCount, float sampleRate, float volume) {
    DSP::renderSynth(phase, toneFrequency, output, sampleCount, sampleRate, volume);
}

float Synth::frequency() const {
    return toneFrequency;
}