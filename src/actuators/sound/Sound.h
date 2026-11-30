#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <atomic>
#include "Synth.h"
#include "SoundFont.h"
#include "StatusSounds.h"
#include "WavDSP.h"
#include "Beep.h"
#include "interfaces/ISoundOutput.h"
#include "../../configuration/config.h"
#include "../../interfaces/IActuator.h"

struct BenchmarkStats {
    uint32_t triggerCount;
    int64_t latencyTotalUs;
    int64_t latencyMaxUs;
    int64_t latencyAvgUs;
    int64_t lastIsrToStartUs;
    int64_t lastStartToBufUs;
    int64_t lastTotalLatencyUs;
    uint32_t blockCount;
    int64_t blockDurationTotalUs;
    int64_t blockDurationMaxUs;
    int64_t blockDurationAvgUs;
    float cpuLoadPercent;
    uint32_t underruns;
    int16_t peakPcm;
    float avgPcm;
    size_t totalBytesWritten;
    int64_t streamElapsedUs;
    int blockSize;
    float sampleRate;
    int64_t idealBlockTimeUs;
};

struct AudioChainStats {
    uint32_t samples = 0;
    uint32_t blocks = 0;
    uint32_t renderDeadlineMisses = 0;
    uint32_t renderLockBusy = 0;
    uint32_t writeFailures = 0;
    int64_t renderStartTotalUs = 0;
    int64_t renderStartMaxUs = 0;
    int64_t bufferReadyTotalUs = 0;
    int64_t bufferReadyMaxUs = 0;
    int64_t writeReturnTotalUs = 0;
    int64_t writeReturnMaxUs = 0;
};

class Sound final : public IActuator {
public:
    explicit Sound(ISoundOutput& output);
    ~Sound();
    Sound(const Sound&) = delete;
    Sound& operator=(const Sound&) = delete;

    bool begin();
    bool init(const char* wavPath, int blockSize = Config::Sound::DEFAULT_BLOCK_SIZE);
    int scanSoundFonts();
    bool initializeStatusSounds();
    void updateStatusSounds(bool charging, bool connected, bool batteryAvailable,
                            uint8_t batteryPercent, uint32_t now);
    bool statusSoundActive() const { return statusSoundBusy.load(); }
    int getSoundFontCount() const;
    const char* getSoundFontName(int index) const;
    bool selectSoundFontIndex(int index);
    bool selectEffectIndex(int index);
    int getEffectCount() const;
    const char* getEffectName(int index) const;
    SoundEffectType getEffectType(int index) const;
    int getEffectIndex() const { return selectedEffectIndex; }

    void setBlockSize(int newBlockSize);
    void triggerMotionInterrupt(int64_t isrTimestamp);
    void renderTaskLoop();
    BenchmarkStats getStats();
    void resetPeriodicStats();
    void resetLatencyMax();

    void setMasterVolume(float volumePercent);
    float getMasterVolume() const;
    void updateMotion(float movement, float roll, float pitch, float rollingSpeed, uint32_t now,
                      int64_t measurementStartUs = 0);
    void beginChainMeasurement();
    AudioChainStats endChainMeasurement();
    void resetRollingSpeed();
    void triggerHeartbeat(float intensity = 0.5f);
    bool update() override;
    void setEnabled(bool enabled) override { this->enabled = enabled; }

    void setEffect(ISoundEffect& effect);
    void setEffectType(SoundEffectType type);
    SoundEffectType getEffectType() const;
    float getSynthFrequency() const;
    const char* getWavStorage() const;
    const char* getWavLoadLog() const;
    int getBlockSize() const;

private:
    bool renderAudioBlock(float* output, int sampleCount, int64_t& measurementStartUs,
                          int64_t& measurementRenderStartUs, uint32_t& measurementGeneration);

    WavDSP wavDsp;
    SoundFont soundFont;
    SoundFont statusSoundFont;
    StatusSoundEvents statusSoundEvents;
    StatusSoundSequence statusSoundSequence;
    bool statusSoundLoaded = false;
    std::atomic<bool> statusSoundBusy{false};
    Synth synth;
    Beep beep;
    ISoundEffect* activeEffect = &synth;
    ISoundOutput& output;
    Speakers speakers = axisSpeakers();
    SemaphoreHandle_t effectMutex = nullptr;

    std::atomic<int> currentBlockSize;
    float* blockBuffer;
    std::atomic<SoundEffectType> currentMode;
    std::atomic<int> selectedEffectIndex{-1};
    int selectedSoundFont = -1;
    bool soundFontLoaded = false;
    int selectedWav = 0;
    bool wavLoaded = false;
    std::atomic<float> masterVolume;
    std::atomic<bool> enabled{true};

    std::atomic<bool> pendingTrigger;
    volatile int64_t currentInterruptTimestamp;
    volatile int64_t currentAudioStartTimestamp;
    BenchmarkStats stats;
    AudioChainStats audioChainStats;
    bool chainMeasurementActive = false;
    uint32_t chainMeasurementGeneration = 0;
    int64_t pendingMeasurementStartUs = 0;
    uint32_t pendingMeasurementGeneration = 0;
    int64_t streamStartUs = 0;
    portMUX_TYPE statsMux;
    TaskHandle_t audioTaskHandle;
    std::atomic<bool> running;
    uint32_t lastMotionTime = 0;
    uint32_t lastHeartbeatCycleTime = 0;
};