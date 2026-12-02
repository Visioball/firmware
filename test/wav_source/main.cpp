#include <cassert>
#include <cstdint>
#include <cstring>

#include "actuators/sound/wav/WavSource.h"
#include "actuators/sound/dsp/DSP.h"
#include "actuators/sound/wav/WAV.h"
#include "actuators/sound/synth/Synth.h"
#include "motion/Motion.h"

int main() {
    constexpr size_t wavBytes = 200 * 1024;
    constexpr size_t reserve = 256 * 1024;
    fakeWav.assign(44 + wavBytes, 0x11);
    std::memcpy(fakeWav.data(), "RIFF", 4);
    std::memcpy(fakeWav.data() + 8, "WAVE", 4);
    const uint16_t pcm = 1, channels = 1, bits = 16;
    const uint32_t rate = 16000, bytes = wavBytes;
    std::memcpy(fakeWav.data() + 20, &pcm, sizeof(pcm));
    std::memcpy(fakeWav.data() + 22, &channels, sizeof(channels));
    std::memcpy(fakeWav.data() + 24, &rate, sizeof(rate));
    std::memcpy(fakeWav.data() + 34, &bits, sizeof(bits));
    std::memcpy(fakeWav.data() + 40, &bytes, sizeof(bytes));

    fakePsramFree = wavBytes + reserve;
    fakePsramLargest = wavBytes;
    WavSource source;
    assert(source.loadFromFile("/test.wav"));
    assert(source.isLoadedInPsram());
    assert(source.getSampleCount() == wavBytes / sizeof(int16_t));
    assert(source.getSample(source.getSampleCount() - 1) == 0x1111);

    DSP::SampleVoice voice;
    voice.init(&source, 16000.0f);
    voice.setEnvelope(0.005f, 0.05f, 1.0f, 0.2f);
    voice.noteOn(1.0f);
    float wavOutput[128] = {};
    DSP::renderWav(voice, 1.0f, wavOutput, 128, 1.0f);
    assert(wavOutput[127] > 0.0f && wavOutput[127] <= 1.0f);

    float phase = 0.0f;
    float synthOutput[4] = {};
    DSP::renderSynth(phase, 1.0f, synthOutput, 4, 4.0f, 1.0f);
    assert(std::fabs(synthOutput[0] + 0.15f) < 0.0001f);
    assert(std::fabs(synthOutput[1]) < 0.0001f);
    assert(std::fabs(synthOutput[2] - 0.15f) < 0.0001f);
    assert(std::fabs(synthOutput[3]) < 0.0001f && phase == 0.0f);
    float remaining = 0.001f;
    float beepOutput[8] = {};
    DSP::renderBeep(phase, remaining, beepOutput, 8, 4000.0f, 1.0f);
    assert(beepOutput[1] > 0.0f && remaining <= 0.0f && beepOutput[7] == 0.0f);

    const float samples[] = {-2.0f, -1.0f, 0.0f, 0.5f, 1.1f};
    int16_t pcmOutput[5] = {};
    int peak = 0;
    int64_t sum = 0;
    DSP::toPcm(samples, pcmOutput, 5, 1.0f, peak, sum);
    assert(pcmOutput[0] == -32768 && pcmOutput[1] == -32767 && pcmOutput[2] == 0);
    assert(pcmOutput[3] == 16383 && pcmOutput[4] == 32767);
    assert(peak == 32768 && sum == 114685);

    MotionState motion;
    motion.rollingLevel = 0.5f;
    motion.angularLevel = 0.5f;
    WAV wav;
    assert(wav.initialize("/test.wav"));
    wav.update(motion);
    float playback[128] = {};
    wav.render(playback, 128, 16000.0f, 1.0f);
    assert(playback[127] > 0.0f);
    Synth synth;
    synth.update(motion);
    assert(std::fabs(synth.frequency() - 425.0f) < 0.001f);
    float synthBlock[4] = {};
    synth.render(synthBlock, 4, 4000.0f, 1.0f);
    assert(synthBlock[0] < 0.0f);

    fakePsramFree = wavBytes + reserve - 1;
    assert(!source.loadFromFile("/test.wav"));
    assert(source.getSampleCount() == 0);

    fakePsramFree = wavBytes + reserve;
    fakePsramLargest = wavBytes - 1;
    assert(!source.loadFromFile("/test.wav"));
    assert(source.getSampleCount() == 0);
}
