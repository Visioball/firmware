#include "Sound.h"
#include "debug/SerialLogging.h"
#include <esp_timer.h>
#include <cmath>
#include <cstring>

Sound::Sound(ISoundOutput& output)
    : output(output), currentBlockSize(Config::Sound::DEFAULT_BLOCK_SIZE),
      blockBuffer(nullptr), currentMode(SoundEffectType::Synth),
      masterVolume(Config::Sound::DEFAULT_VOLUME / 100.0f), pendingTrigger(false),
      currentInterruptTimestamp(0), currentAudioStartTimestamp(0),
      audioTaskHandle(nullptr), running(false) {
    statsMux = portMUX_INITIALIZER_UNLOCKED;
    memset(&stats, 0, sizeof(stats));
}

Sound::~Sound() {
    running = false;
    free(blockBuffer);
    if (effectMutex) vSemaphoreDelete(effectMutex);
}

bool Sound::begin() {
    if (!LittleFS.begin(false)) {
        LOG_PRINTLN("[SYSTEM] LittleFS mount failed, formatting...");
        if (!LittleFS.begin(true)) {
            LOG_PRINTLN("[SYSTEM] FATAL: LittleFS unavailable!");
            return false;
        }
    }
    LOG_PRINTF("[SYSTEM] LittleFS mounted: %u KB used / %u KB total\n",
               static_cast<unsigned int>(LittleFS.usedBytes() / 1024),
               static_cast<unsigned int>(LittleFS.totalBytes() / 1024));
    constexpr char TRACK[] = "/Hedwigs Theme.wav";
    if (!LittleFS.exists(TRACK)) {
        LOG_PRINTF("[SYSTEM] WARNING: %s not found! Run 'pio run -t uploadfs'\n", TRACK);
    }
    if (!init(TRACK)) {
        LOG_PRINTLN("[SYSTEM] FATAL: Audio Engine initialization failed!");
        return false;
    }
    if (scanSoundFonts() > 0) {
        LOG_PRINTLN("[SYSTEM] SoundFonts ready; select via BLE or serial keys 1..9.");
    } else {
        LOG_PRINTLN("[SYSTEM] WARNING: No SoundFont (.sf2) files found on LittleFS!");
    }
    if (!initializeStatusSounds()) {
        LOG_PRINTLN("[SYSTEM] Continuing without status sounds; check LittleFS audio files");
    }
    setEffectType(SoundEffectType::Synth);
    return true;
}

bool Sound::init(const char* wavPath, int blockSize) {
    currentBlockSize = blockSize == 256 ? 256 : 128;
    effectMutex = xSemaphoreCreateMutex();
    blockBuffer = static_cast<float*>(calloc(256, sizeof(float)));
    if (!effectMutex || !blockBuffer) {
        LOG_PRINTLN("[SOUND] Unable to allocate renderer resources");
        return false;
    }
    if (!wav.initialize(wavPath)) {
        LOG_PRINTLN("[SOUND] Unable to load WAV source");
        return false;
    }
    wav.scanFiles();
    for (int i = 0; i < wav.count(); ++i) {
        if (strcmp(wav.path(i), wavPath) == 0) {
            selectedWav = i;
            wavLoaded = true;
        }
    }
    stats.sampleRate = wav.sampleRate();
    stats.blockSize = currentBlockSize;
    stats.idealBlockTimeUs = static_cast<int64_t>(currentBlockSize * 1000000.0f / stats.sampleRate);
    if (!output.begin(static_cast<uint32_t>(stats.sampleRate), currentBlockSize)) return false;
    streamStartUs = esp_timer_get_time();
    running = true;
    return true;
}

int Sound::scanSoundFonts() { return soundFont.scanFiles(); }

bool Sound::initializeStatusSounds() {
    xSemaphoreTake(effectMutex, portMAX_DELAY);
    statusSoundLoaded = statusSoundFont.load("/Xylophone.sf2");
    if (statusSoundLoaded) {
        statusSoundFont.setSampleRate(stats.sampleRate);
        statusSoundSequence.enqueue(StatusSound::Startup);
        statusSoundBusy = true;
    } else {
        LOG_PRINTLN("[SOUND] Cannot load /Xylophone.sf2; status sounds unavailable");
    }
    xSemaphoreGive(effectMutex);
    return statusSoundLoaded;
}

void Sound::updateStatusSounds(bool chargerConnected, bool connected, bool batteryAvailable,
                              uint8_t batteryPercent, uint32_t now) {
    if (!statusSoundLoaded) return;
    xSemaphoreTake(effectMutex, portMAX_DELAY);
    const uint8_t events = statusSoundEvents.update(
        chargerConnected, connected, batteryAvailable, batteryPercent, now);
    if (!statusSoundEvents.warningEnabled()) statusSoundSequence.cancelLowBattery();
    for (StatusSound event : {StatusSound::ChargerConnected, StatusSound::ChargerDisconnected,
                             StatusSound::BluetoothConnected, StatusSound::BluetoothDisconnected,
                             StatusSound::LowBattery}) {
        if ((events & statusSoundFlag(event)) && !statusSoundSequence.enqueue(event)) {
            LOG_PRINTF("[SOUND] Status sound queue full; event %u rejected\n",
                       static_cast<unsigned int>(event));
        }
    }
    statusSoundBusy = statusSoundSequence.busy() || statusSoundFont.hasActiveVoices();
    xSemaphoreGive(effectMutex);
}

int Sound::getSoundFontCount() const { return soundFont.count(); }
const char* Sound::getSoundFontName(int index) const { return soundFont.name(index); }

bool Sound::selectSoundFontIndex(int index) {
    if (index < 0 || index >= getSoundFontCount()) return false;
    xSemaphoreTake(effectMutex, portMAX_DELAY);
    activeEffect = nullptr;
    currentMode = SoundEffectType::Silent;
    selectedEffectIndex = -1;
    wav.unload();
    wavLoaded = false;
    const bool selected = soundFont.select(index);
    soundFontLoaded = selected;
    if (selected) selectedSoundFont = index;
    else LOG_PRINTF("[SOUND] Failed to load SoundFont: %s\n", soundFont.name(index));
    xSemaphoreGive(effectMutex);
    return selected;
}

int Sound::getEffectCount() const { return getSoundFontCount() + wav.count() + 1; }

const char* Sound::getEffectName(int index) const {
    const int count = getSoundFontCount();
    if (index < 0 || index >= getEffectCount()) return "";
    if (index < count) return soundFont.name(index);
    if (index < count + wav.count()) return wav.name(index - count);
    return "Synth";
}

SoundEffectType Sound::getEffectType(int index) const {
    if (index < 0 || index >= getEffectCount()) return SoundEffectType::Silent;
    if (index < getSoundFontCount()) return SoundEffectType::SoundFont;
    if (index < getSoundFontCount() + wav.count()) return SoundEffectType::WAV;
    return SoundEffectType::Synth;
}

bool Sound::selectEffectIndex(int index) {
    const int count = getSoundFontCount();
    if (index < 0 || index >= getEffectCount()) return false;
    if (index < count) {
        if (!selectSoundFontIndex(index)) return false;
        setEffectType(SoundEffectType::SoundFont);
    } else if (index < count + wav.count()) {
        const int wavIndex = index - count;
        xSemaphoreTake(effectMutex, portMAX_DELAY);
        activeEffect = nullptr;
        currentMode = SoundEffectType::Silent;
        selectedEffectIndex = -1;
        soundFont.clear();
        soundFontLoaded = false;
        if (!wavLoaded || selectedWav != wavIndex) {
            selectedWav = wavIndex;
            wavLoaded = wav.initialize(wav.path(selectedWav), stats.sampleRate);
        } else {
            wav.restart(stats.sampleRate);
        }
        if (!wavLoaded) {
            LOG_PRINTF("[SOUND] Failed to load WAV: %s\n", wav.path(selectedWav));
        }
        xSemaphoreGive(effectMutex);
        if (!wavLoaded) return false;
        setEffectType(SoundEffectType::WAV);
    } else {
        setEffectType(SoundEffectType::Synth);
    }
    return true;
}

void Sound::setBlockSize(int size) {
    if (size != 128 && size != 256) {
        LOG_PRINTLN("[SOUND] Block size must be 128 or 256");
        return;
    }
    taskENTER_CRITICAL(&statsMux);
    currentBlockSize = size;
    stats.blockSize = size;
    stats.idealBlockTimeUs = static_cast<int64_t>(size * 1000000.0f / stats.sampleRate);
    taskEXIT_CRITICAL(&statsMux);
}

void Sound::triggerMotionInterrupt(int64_t timestamp) {
    taskENTER_CRITICAL_ISR(&statsMux);
    currentInterruptTimestamp = timestamp;
    pendingTrigger = true;
    taskEXIT_CRITICAL_ISR(&statsMux);
    if (audioTaskHandle) vTaskNotifyGiveFromISR(audioTaskHandle, nullptr);
}

void Sound::updateMotion(const MotionState &motion, uint32_t now, int64_t measurementStartUs) {
    static bool rollingSpeedUnavailable = false;
    static bool linearAccelerationUnavailable = false;
    static bool angularSpeedUnavailable = false;
    if (!motion.angularSpeedValid) {
        if (!angularSpeedUnavailable) {
            LOG_PRINTLN("[MOTION] Angular speed unavailable; synth uses stationary speed.");
            angularSpeedUnavailable = true;
        }
    } else {
        angularSpeedUnavailable = false;
    }
    if (!motion.rollingSpeedValid) {
        if (!rollingSpeedUnavailable) {
            LOG_PRINTLN("[MOTION] Rolling speed unavailable; audio uses stationary speed.");
            rollingSpeedUnavailable = true;
        }
    } else {
        rollingSpeedUnavailable = false;
    }
    if (!motion.linearAccelerationValid) {
        if (!linearAccelerationUnavailable) {
            LOG_PRINTLN("[MOTION] Linear acceleration unavailable; SF2 uses rolling speed only.");
            linearAccelerationUnavailable = true;
        }
    } else {
        linearAccelerationUnavailable = false;
    }
    xSemaphoreTake(effectMutex, portMAX_DELAY);
    wav.update(motion);
    soundFont.update(motion);
    if (activeEffect && activeEffect != &wav && activeEffect != &soundFont)
        activeEffect->update(motion);
    if (measurementStartUs) {
        taskENTER_CRITICAL(&statsMux);
        if (chainMeasurementActive) {
            pendingMeasurementStartUs = measurementStartUs;
            pendingMeasurementGeneration = chainMeasurementGeneration;
        }
        taskEXIT_CRITICAL(&statsMux);
    }
    xSemaphoreGive(effectMutex);

    if (motion.angularMoving) {
        lastMotionTime = now;
    } else if (now - lastMotionTime >= 300 && now - lastHeartbeatCycleTime >= 1000) {
        lastHeartbeatCycleTime = now;
        triggerHeartbeat(0.5f);
    }
}

void Sound::beginChainMeasurement() {
    taskENTER_CRITICAL(&statsMux);
    ++chainMeasurementGeneration;
    audioChainStats = {};
    chainMeasurementActive = true;
    taskEXIT_CRITICAL(&statsMux);
}

AudioChainStats Sound::endChainMeasurement() {
    taskENTER_CRITICAL(&statsMux);
    chainMeasurementActive = false;
    const AudioChainStats result = audioChainStats;
    taskEXIT_CRITICAL(&statsMux);
    return result;
}

void Sound::resetRollingSpeed() {
    xSemaphoreTake(effectMutex, portMAX_DELAY);
    wav.update(MotionState{});
    soundFont.resetMotion();
    xSemaphoreGive(effectMutex);
}

void Sound::triggerHeartbeat(float intensity) {
    xSemaphoreTake(effectMutex, portMAX_DELAY);
    if (activeEffect) activeEffect->triggerHeartbeat(intensity);
    xSemaphoreGive(effectMutex);
}

bool Sound::update() {
    return true;
}

void Sound::setMasterVolume(float percent) {
    if (!std::isfinite(percent)) {
        LOG_PRINTLN("[SOUND] Volume must be finite");
        return;
    }
    percent = constrain(percent, 0.0f, Config::Sound::MAX_VOLUME);
    const float value = percent / 100.0f;
    if (std::fabs(value - masterVolume.load()) > 0.001f) {
        LOG_PRINTF("[SOUND] Master volume: %.0f%% -> %.0f%%\n", getMasterVolume(), percent);
        masterVolume = value;
    }
}

float Sound::getMasterVolume() const { return masterVolume * 100.0f; }
SoundEffectType Sound::getEffectType() const { return currentMode; }
const char* Sound::getWavStorage() const { return wav.storageType(); }
const char* Sound::getWavLoadLog() const { return wav.loadLog(); }
int Sound::getBlockSize() const { return currentBlockSize; }

float Sound::getSynthFrequency() const {
    xSemaphoreTake(effectMutex, portMAX_DELAY);
    const float value = synth.frequency();
    xSemaphoreGive(effectMutex);
    return value;
}

void Sound::setEffect(ISoundEffect& effect) {
    xSemaphoreTake(effectMutex, portMAX_DELAY);
    activeEffect = &effect;
    currentMode = effect.type();
    switch (effect.type()) {
    case SoundEffectType::SoundFont: selectedEffectIndex = selectedSoundFont; break;
    case SoundEffectType::WAV: selectedEffectIndex = getSoundFontCount() + selectedWav; break;
    case SoundEffectType::Synth: selectedEffectIndex = getEffectCount() - 1; break;
    default: selectedEffectIndex = -1; break;
    }
    effect.start();
    xSemaphoreGive(effectMutex);
    resetLatencyMax();
}

void Sound::setEffectType(SoundEffectType type) {
    switch (type) {
    case SoundEffectType::SoundFont:
        if (!soundFontLoaded && !selectSoundFontIndex(selectedSoundFont >= 0 ? selectedSoundFont : 0)) {
            LOG_PRINTLN("[SOUND] SoundFont selection failed");
            break;
        }
        setEffect(soundFont);
        break;
    case SoundEffectType::WAV:
        if (!wavLoaded) {
            if (!selectEffectIndex(getSoundFontCount() + selectedWav)) {
                LOG_PRINTLN("[SOUND] WAV selection failed");
            }
        } else {
            setEffect(wav);
        }
        break;
    case SoundEffectType::Synth: setEffect(synth); break;
    case SoundEffectType::Beep: setEffect(beep); break;
    case SoundEffectType::Silent:
        xSemaphoreTake(effectMutex, portMAX_DELAY);
        activeEffect = nullptr;
        currentMode = type;
        selectedEffectIndex = -1;
        xSemaphoreGive(effectMutex);
        resetLatencyMax();
        break;
    }
}

bool Sound::renderAudioBlock(float* output, int count, int64_t& measurementStartUs,
                             int64_t& measurementRenderStartUs, uint32_t& measurementGeneration) {
    memset(output, 0, count * sizeof(float));
    // Keep streaming silence while a control operation loads a SoundFont.
    if (xSemaphoreTake(effectMutex, 0) != pdTRUE) return false;
    if (activeEffect && enabled) {
        measurementStartUs = pendingMeasurementStartUs;
        measurementGeneration = pendingMeasurementGeneration;
        pendingMeasurementStartUs = 0;
        if (measurementStartUs) measurementRenderStartUs = esp_timer_get_time();
        const float playbackVolume = masterVolume.load() * (statusSoundBusy ? 0.25f : 1.0f);
        activeEffect->render(output, count, stats.sampleRate, playbackVolume);
    }
    if (statusSoundLoaded && statusSoundBusy) {
        const StatusSoundSequence::Step step = statusSoundSequence.update(millis());
        if (step.release) statusSoundFont.allNotesOff();
        if (step.midi >= 0) statusSoundFont.noteOn(step.midi, 0.65f);
        statusSoundFont.render(output, count, stats.sampleRate, Config::Sound::STATUS_VOLUME / 100.0f);
        statusSoundBusy = statusSoundSequence.busy() || statusSoundFont.hasActiveVoices();
    }
    xSemaphoreGive(effectMutex);
    return true;
}

void Sound::renderTaskLoop() {
    audioTaskHandle = xTaskGetCurrentTaskHandle();
    int16_t pcm[256];
    while (running) {
        const int64_t blockStart = esp_timer_get_time();
        int64_t interruptTimestamp = 0;
        taskENTER_CRITICAL(&statsMux);
        const bool triggered = pendingTrigger.exchange(false);
        if (triggered) interruptTimestamp = currentInterruptTimestamp;
        taskEXIT_CRITICAL(&statsMux);
        if (triggered) {
            currentAudioStartTimestamp = esp_timer_get_time();
            if (xSemaphoreTake(effectMutex, 0) == pdTRUE) {
                if (activeEffect && currentMode == SoundEffectType::SoundFont) activeEffect->start();
                xSemaphoreGive(effectMutex);
            }
        }
        const int count = currentBlockSize;
        int64_t measurementStartUs = 0;
        int64_t measurementRenderStartUs = 0;
        uint32_t measurementGeneration = 0;
        const bool renderLockAcquired = renderAudioBlock(
            blockBuffer, count, measurementStartUs, measurementRenderStartUs,
            measurementGeneration);
        const int64_t blockEnd = esp_timer_get_time();
        const int64_t duration = blockEnd - blockStart;
        int peak = 0;
        int64_t sum = 0;
        DSP::toPcm(blockBuffer, pcm, count, Config::Sound::OUTPUT_GAIN, peak, sum);
        size_t bytesWritten = 0;
        const bool writeSucceeded = output.write(pcm, count, speakers, bytesWritten);
        const int64_t writeReturned = measurementStartUs ? esp_timer_get_time() : 0;
        taskENTER_CRITICAL(&statsMux);
        if (chainMeasurementActive) {
            ++audioChainStats.blocks;
            if (!renderLockAcquired) ++audioChainStats.renderLockBusy;
            if (duration > stats.idealBlockTimeUs) ++audioChainStats.renderDeadlineMisses;
            if (!writeSucceeded) ++audioChainStats.writeFailures;
        }
        if (!writeSucceeded) {
            taskEXIT_CRITICAL(&statsMux);
            running = false;
            LOG_PRINTLN("[SOUND] Renderer stopped after output failure");
            return;
        }
        if (measurementStartUs && chainMeasurementActive &&
            measurementGeneration == chainMeasurementGeneration) {
            const int64_t toRender = measurementRenderStartUs - measurementStartUs;
            const int64_t toBuffer = blockEnd - measurementStartUs;
            const int64_t toWrite = writeReturned - measurementStartUs;
            audioChainStats.samples++;
            audioChainStats.renderStartTotalUs += toRender;
            audioChainStats.renderStartMaxUs = max(audioChainStats.renderStartMaxUs, toRender);
            audioChainStats.bufferReadyTotalUs += toBuffer;
            audioChainStats.bufferReadyMaxUs = max(audioChainStats.bufferReadyMaxUs, toBuffer);
            audioChainStats.writeReturnTotalUs += toWrite;
            audioChainStats.writeReturnMaxUs = max(audioChainStats.writeReturnMaxUs, toWrite);
        }
        if (triggered) {
            const int64_t latency = blockEnd - interruptTimestamp;
            stats.triggerCount++;
            stats.latencyTotalUs += latency;
            if (latency > stats.latencyMaxUs) stats.latencyMaxUs = latency;
            stats.lastIsrToStartUs = currentAudioStartTimestamp - interruptTimestamp;
            stats.lastStartToBufUs = blockEnd - currentAudioStartTimestamp;
            stats.lastTotalLatencyUs = latency;
        }
        stats.blockCount++;
        stats.blockDurationTotalUs += duration;
        if (duration > stats.blockDurationMaxUs) stats.blockDurationMaxUs = duration;
        if (duration > stats.idealBlockTimeUs) stats.underruns++;
        if (peak > stats.peakPcm) stats.peakPcm = min(peak, 32767);
        stats.avgPcm = static_cast<float>(sum) / count;
        stats.totalBytesWritten += bytesWritten;
        taskEXIT_CRITICAL(&statsMux);
    }
}

BenchmarkStats Sound::getStats() {
    taskENTER_CRITICAL(&statsMux);
    BenchmarkStats result = stats;
    result.streamElapsedUs = esp_timer_get_time() - streamStartUs;
    taskEXIT_CRITICAL(&statsMux);
    if (result.blockCount) {
        result.blockDurationAvgUs = result.blockDurationTotalUs / result.blockCount;
        result.cpuLoadPercent = result.blockDurationAvgUs * 100.0f / result.idealBlockTimeUs;
    }
    if (result.triggerCount) result.latencyAvgUs = result.latencyTotalUs / result.triggerCount;
    return result;
}

void Sound::resetPeriodicStats() {
    taskENTER_CRITICAL(&statsMux);
    stats.blockCount = 0;
    stats.blockDurationTotalUs = 0;
    stats.blockDurationMaxUs = 0;
    stats.peakPcm = 0;
    stats.avgPcm = 0.0f;
    stats.totalBytesWritten = 0;
    streamStartUs = esp_timer_get_time();
    taskEXIT_CRITICAL(&statsMux);
}

void Sound::resetLatencyMax() {
    taskENTER_CRITICAL(&statsMux);
    stats.latencyMaxUs = 0;
    stats.latencyTotalUs = 0;
    stats.triggerCount = 0;
    taskEXIT_CRITICAL(&statsMux);
}
