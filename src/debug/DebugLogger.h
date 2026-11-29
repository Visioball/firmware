#pragma once
#include <Arduino.h>

class Sound;
class Bmi270Sensor;

class DebugLogger {
public:
    DebugLogger(Sound& sound, Bmi270Sensor& sensor, volatile uint32_t& isrCounter)
        : sound(sound), sensor(sensor), hardwareIsrCounter(isrCounter) {}
    void printStartupBanner(int resetReason);
    void printTaskStarted(const char* taskName, int core, int priority);
    void printFileSystemMountFailed();
    void printFileSystemFailure();
    void printFileSystemReady(size_t usedBytes, size_t totalBytes);
    void printMissingAudioTrack(const char* path);
    void printAudioInitializationFailed();
    void printSoundFontStatus(int count);

    void update();
    void handleSerialCommands();
    bool chainMeasurementRunning() const { return chainMeasurementActive; }
    void recordChainUpdate(int64_t startUs, int64_t motionReadyUs, int64_t audioReadyUs,
                           int64_t actuatorsReadyUs, bool succeeded);

    void togglePrint();
    void setPrintEnabled(bool enabled);
    bool isPrintEnabled() const { return printEnabled; }

    void toggleAutoBlockSize();
    bool isAutoBlockSize() const { return autoToggleBlockSize; }

    void printVolumeChanged(float volumePercent);
    void printModeChanged(const char* modeName);

private:
    void startChainMeasurement();
    void finishChainMeasurement(int64_t nowUs);

    Sound& sound;
    Bmi270Sensor& sensor;
    volatile uint32_t& hardwareIsrCounter;
    uint32_t lastLogTime = 0;
    uint32_t lastBlockSizeSwitchTime = 0;
    bool printEnabled = false;
    bool autoToggleBlockSize = false;
    bool dataReadyIntActive = false;
    uint32_t prevReportedIsrCount = 0;
    bool chainMeasurementActive = false;
    int64_t chainStartedUs = 0;
    uint32_t chainUpdates = 0;
    uint32_t chainFailures = 0;
    uint32_t chainIntervals = 0;
    int64_t previousStartUs = 0;
    int64_t intervalTotalUs = 0;
    int64_t intervalMaxUs = 0;
    int64_t motionTotalUs = 0;
    int64_t motionMaxUs = 0;
    int64_t audioControlTotalUs = 0;
    int64_t audioControlMaxUs = 0;
    int64_t actuatorsTotalUs = 0;
    int64_t actuatorsMaxUs = 0;
    int64_t ledEndTotalUs = 0;
    int64_t ledEndMaxUs = 0;
};

