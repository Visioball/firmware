#include <cassert>
#include <cstdint>
#include <cstring>

#include "actuators/sound/WavSource.h"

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

    fakePsramFree = wavBytes + reserve - 1;
    assert(!source.loadFromFile("/test.wav"));
    assert(source.getSampleCount() == 0);

    fakePsramFree = wavBytes + reserve;
    fakePsramLargest = wavBytes - 1;
    assert(!source.loadFromFile("/test.wav"));
    assert(source.getSampleCount() == 0);
}
