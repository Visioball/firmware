#include <cassert>
#include <cmath>
#include <fstream>
#include <iterator>

#include "actuators/sound/soundfont/SoundFont.h"

int main(int argc, char **argv) {
    assert(argc == 2);
    std::ifstream input(argv[1], std::ios::binary);
    assert(input);
    fakeWav.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());

    SoundFont font(false);
    assert(font.load("/test.sf2"));
    font.setSampleRate(44100.0f);
    float silence[1024] = {};
    MotionState moving;
    moving.movementStarted = true;
    moving.activityLevel = 1.0f;
    font.update(moving);
    font.render(silence, 1024, 44100.0f, 1.0f);
    assert(!font.hasActiveVoices());
    font.noteOn(60, 0.6f);
    assert(font.hasActiveVoices());
    float output[1024] = {};
    font.render(output, 1024, 44100.0f, 1.0f);
    float peak = 0.0f;
    for (float sample : output) {
        assert(std::isfinite(sample));
        if (std::fabs(sample) > peak) peak = std::fabs(sample);
    }
    assert(peak > 0.00001f);
    font.allNotesOff();

    SoundFont playback;
    assert(playback.load("/test.sf2"));
    playback.update(moving);
    float motionOutput[1024] = {};
    playback.render(motionOutput, 1024, 44100.0f, 1.0f);
    assert(playback.hasActiveVoices());
    bool audible = false;
    for (float sample : motionOutput) audible = audible || std::fabs(sample) > 0.00001f;
    assert(audible);
}
