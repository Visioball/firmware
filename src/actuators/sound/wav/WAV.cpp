#include "WAV.h"
#include "../../../SerialLogging.h"
#include <Arduino.h>
#include "../../../configuration/config.h"
#include "motion/Motion.h"

int WAV::scanFiles() {
    trackCount = 0;
    File root = LittleFS.open("/");
    if (!root || !root.isDirectory()) {
        LOG_PRINTLN("[WAV] Cannot scan LittleFS root");
        return 0;
    }
    File file = root.openNextFile();
    while (file && trackCount < MAX_TRACKS) {
        String filename = file.name();
        if (!file.isDirectory() && (filename.endsWith(".wav") || filename.endsWith(".WAV"))) {
            String fullPath = filename.startsWith("/") ? filename : "/" + filename;
            String title = filename.startsWith("/") ? filename.substring(1) : filename;
            title.remove(title.length() - 4);
            if (fullPath.length() >= sizeof(trackPaths[0])) {
                LOG_PRINTF("[WAV] Filename too long: %s\n", filename.c_str());
            } else {
                strcpy(trackPaths[trackCount], fullPath.c_str());
                strcpy(trackNames[trackCount], title.c_str());
                ++trackCount;
            }
        }
        file = root.openNextFile();
    }
    for (int i = 0; i < trackCount - 1; ++i) {
        for (int j = i + 1; j < trackCount; ++j) {
            if (strcmp(trackNames[i], trackNames[j]) > 0) {
                char path[64], name[64];
                strcpy(path, trackPaths[i]);
                strcpy(name, trackNames[i]);
                strcpy(trackPaths[i], trackPaths[j]);
                strcpy(trackNames[i], trackNames[j]);
                strcpy(trackPaths[j], path);
                strcpy(trackNames[j], name);
            }
        }
    }
    return trackCount;
}

const char* WAV::name(int index) const {
    return index >= 0 && index < trackCount ? trackNames[index] : "";
}

const char* WAV::path(int index) const {
    return index >= 0 && index < trackCount ? trackPaths[index] : "";
}

bool WAV::initialize(const char* wavPath, float outputRate) {
    if (!source.loadFromFile(wavPath, true)) return false;
    restart(outputRate);
    return true;
}

void WAV::restart(float outputRate) {
    float rate = (float)source.getSampleRate();
    voice.init(&source, outputRate > 0.0f ? outputRate : rate);
    voice.setEnvelope(0.005f, 0.05f, 1.0f, 0.2f);
    voice.noteOn(1.0f, 12000.0f);
}

void WAV::start() {
    voice.noteOn(1.0f, 12000.0f);
}

void WAV::update(const MotionState &motion) {
    playbackSpeed = 1.0f + motion.rollingLevel;
}

void WAV::render(float* output, int sampleCount, float, float volume) {
    DSP::renderWav(voice, playbackSpeed, output, sampleCount, volume);
}

float WAV::sampleRate() const {
    return (float)source.getSampleRate();
}

const char* WAV::storageType() const {
    return source.isLoadedInPsram() ? "PSRAM" : (source.isFlashMapped() ? "FLASH-MAPPED" : "NONE");
}

const char* WAV::loadLog() const {
    return source.getLoadLog();
}