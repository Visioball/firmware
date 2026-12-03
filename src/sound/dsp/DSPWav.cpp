#include "DSP.h"
#include "../wav/WavSource.h"

void DSP::SampleVoice::init(const WavSource *source, float rate) {
    wav = source;
    sampleRate = rate;
    phase = 0.0f;
    envelope.setSampleRate(rate);
    filterA.setSampleRate(rate);
    filterB.setSampleRate(rate);
}

void DSP::SampleVoice::render(float *output, int count, float gain) {
    for (int i = 0; i < count; i++) {
        size_t total = wav->getSampleCount();
        size_t index = (size_t)phase;
        size_t next = (index + 1) % total;
        float fraction = phase - (float)index;
        float sample = ((float)wav->getSample(index) + fraction * (wav->getSample(next) - wav->getSample(index))) / 32768.0f;
        sample *= envelope.process();
        sample = filterB.process(filterA.process(sample));
        output[i] += sample * gain;
        phase += tempo * pitch * wav->getSampleRate() / sampleRate;
        if (phase >= total) phase = fmodf(phase, (float)total);
    }
}

void DSP::renderWav(SampleVoice &voice, float playbackSpeed, float *output, int count, float volume) {
    voice.setPitch(1.0f);
    voice.setTempo(playbackSpeed);
    voice.setCutoff(16000.0f);
    voice.render(output, count, 0.9f);
    for (int i = 0; i < count; i++) {
        output[i] = constrain(output[i] * volume, -1.0f, 1.0f);
    }
}
