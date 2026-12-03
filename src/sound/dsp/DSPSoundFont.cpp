#include "DSP.h"
#include "../soundfont/SoundFont.h"
#include <math.h>

void DSP::startSoundFontNote(SoundFont &font, int midiNote, float noteVelocity) {
    if (font.isBusyLoading || !font.sampleData || font.zoneCount == 0) return;
    midiNote = constrain(midiNote, 0, 127);
    int velocityValue = constrain((int)(noteVelocity * 127), 1, 127);

    for (size_t zoneIndex = 0; zoneIndex < font.zoneCount; zoneIndex++) {
        const SoundFontZone& zone = font.zones[zoneIndex];
        if (midiNote < zone.loKey || midiNote > zone.hiKey) continue;
        if (velocityValue < zone.loVel || velocityValue > zone.hiVel) continue;

        int voiceIndex = font.allocateVoice();
        if (voiceIndex < 0) continue;
        SoundFontVoice& voice = font.voices[voiceIndex];
        voice.active = true;
        voice.note = midiNote;
        voice.velocity = noteVelocity;
        voice.sampleStart = zone.sampleStart;
        voice.sampleEnd = zone.sampleEnd;
        voice.loopStart = zone.loopStart;
        voice.loopEnd = zone.loopEnd;
        voice.loopMode = zone.loopMode;
        voice.samplePosition = 0.0;

        double semitoneOffset = midiNote - (double)zone.rootKey +
            ((double)zone.coarseTune + (double)zone.fineTune / 100.0);
        voice.pitchRatio = ((double)zone.sampleRate / font.currentSampleRate) * pow(2.0, semitoneOffset / 12.0);
        voice.voiceGain = noteVelocity * zone.attenuation;
        voice.pan = zone.pan;
        voice.envState = SoundFontVoice::ENV_ATTACK;
        voice.envLevel = 0.0f;
        voice.attackStep = zone.attackSec > 0.0005f
            ? 1.0f / (zone.attackSec * font.currentSampleRate) : 1.0f;
        voice.holdSamplesLeft = (uint32_t)(zone.holdSec * font.currentSampleRate);
        float decayTime = zone.decaySec > 0.05f ? zone.decaySec : 0.05f;
        voice.decayFactor = expf(-6.907755f / (decayTime * font.currentSampleRate));
        voice.sustainLevel = zone.sustainLevel;
        float releaseTime = zone.releaseSec > 0.02f ? zone.releaseSec : 0.02f;
        voice.releaseFactor = expf(-6.907755f / (releaseTime * font.currentSampleRate));
        voice.age = 0;
        voice.filter.setSampleRate(font.currentSampleRate);
        voice.filter.setCutoff(zone.initialFilterCutoff);
    }
}

void DSP::renderSoundFont(SoundFont &font, float *output, int count,
                          float outputRate, float volume) {
    if (font.isBusyLoading || !font.sampleData || font.zoneCount == 0) return;
    font.currentSampleRate = outputRate;
    font.masterFilter.setSampleRate(outputRate);
    const float noteStep = 1.0f / (font.motion.intervalSeconds() * outputRate);

    for (int sample = 0; sample < count; sample++) {
        if (font.motionNotesEnabled && font.motion.advance(noteStep)) {
            font.noteOn(font.motion.note(static_cast<unsigned int>(random(5))), font.motion.velocity());
            font.motion.setNextInterval(static_cast<unsigned int>(random(80, 121)));
        }

        float mix = 0.0f;
        for (int voiceIndex = 0; voiceIndex < SoundFont::MAX_VOICES; voiceIndex++) {
            SoundFontVoice& voice = font.voices[voiceIndex];
            if (!voice.active) continue;
            voice.age++;

            switch (voice.envState) {
            case SoundFontVoice::ENV_ATTACK:
                voice.envLevel += voice.attackStep;
                if (voice.envLevel >= 1.0f) {
                    voice.envLevel = 1.0f;
                    voice.envState = voice.holdSamplesLeft > 0
                        ? SoundFontVoice::ENV_HOLD : SoundFontVoice::ENV_DECAY;
                }
                break;
            case SoundFontVoice::ENV_HOLD:
                if (voice.holdSamplesLeft > 0) voice.holdSamplesLeft--;
                else voice.envState = SoundFontVoice::ENV_DECAY;
                break;
            case SoundFontVoice::ENV_DECAY:
                voice.envLevel *= voice.decayFactor;
                if (voice.envLevel <= voice.sustainLevel) {
                    voice.envLevel = voice.sustainLevel;
                    if (voice.sustainLevel <= 0.001f) voice.envState = SoundFontVoice::ENV_RELEASE;
                }
                break;
            case SoundFontVoice::ENV_SUSTAIN:
                break;
            case SoundFontVoice::ENV_RELEASE:
                voice.envLevel *= voice.releaseFactor;
                if (voice.envLevel <= 0.0005f) {
                    voice.envLevel = 0.0f;
                    voice.envState = SoundFontVoice::ENV_IDLE;
                    voice.active = false;
                    continue;
                }
                break;
            default:
                voice.active = false;
                continue;
            }

            uint32_t sampleIndex = voice.sampleStart + (uint32_t)voice.samplePosition;
            if (sampleIndex >= voice.sampleEnd) {
                voice.active = false;
                continue;
            }

            float fraction = (float)(voice.samplePosition - floor(voice.samplePosition));
            int16_t sample0 = font.sampleData[sampleIndex];
            int16_t sample1 = sampleIndex + 1 < voice.sampleEnd ? font.sampleData[sampleIndex + 1] : sample0;
            float value = ((float)sample0 + fraction * (float)(sample1 - sample0)) / 32768.0f;
            mix += voice.filter.process(value) * voice.envLevel * voice.voiceGain;

            voice.samplePosition += voice.pitchRatio;
            if (voice.loopMode == 1 && voice.sampleStart + (uint32_t)voice.samplePosition >= voice.loopEnd) {
                voice.samplePosition -= (double)(voice.loopEnd - voice.loopStart);
            } else if (voice.sampleStart + (uint32_t)voice.samplePosition >= voice.sampleEnd) {
                voice.active = false;
            }
        }
        output[sample] += font.masterFilter.process(mix) * volume;
    }
}
