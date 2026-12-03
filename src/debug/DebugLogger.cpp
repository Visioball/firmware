#include "DebugLogger.h"
#include "SerialLogging.h"
#include "../motion/Motion.h"
#include <cmath>

void DebugLogger::printMotion(const Motion& motion, const Orientation& orientationEstimate) {
    const Vector3& acceleration = motion.getAccelerationValue();
    const Vector3& gyroscope = motion.getGyroscopeValue();
    const float magnitude = sqrtf(acceleration.x * acceleration.x +
                                  acceleration.y * acceleration.y +
                                  acceleration.z * acceleration.z);
    LOG_PRINTF("Accel (g): X % .3f Y % .3f Z % .3f | "
               "Gyro (deg/s): X % .2f Y % .2f Z % .2f",
               acceleration.x, acceleration.y, acceleration.z,
               gyroscope.x, gyroscope.y, gyroscope.z);
    if (magnitude > 0.0f) {
        LOG_PRINTF(" | Accel direction: X % .3f Y % .3f Z % .3f",
                   acceleration.x / magnitude, acceleration.y / magnitude,
                   acceleration.z / magnitude);
    } else {
        LOG_PRINT(" | Accel direction unavailable");
    }
    Quaternion orientation;
    if (orientationEstimate.getOrientation(orientation)) {
        LOG_PRINTF(" | Orientation (w,x,y,z): %.3f %.3f %.3f %.3f",
                   orientation.w, orientation.x, orientation.y, orientation.z);
    } else {
        LOG_PRINT(" | Orientation unavailable");
    }
    LOG_PRINTLN();
}

#ifdef VISIOBALL_BMI270
#include "../sound/Sound.h"
#include "../motion/sensors/Bmi270Sensor.h"
#include "../connections/ble.h"
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_timer.h>

namespace {
constexpr int64_t CHAIN_MEASUREMENT_US = 3000000;
}

void DebugLogger::startChainMeasurement() {
    if (chainMeasurementActive) {
        Serial.println("[CHAIN] Measurement already running.");
        return;
    }
    chainUpdates = 0;
    chainFailures = 0;
    chainIntervals = 0;
    previousStartUs = intervalTotalUs = intervalMaxUs = 0;
    motionTotalUs = motionMaxUs = 0;
    audioControlTotalUs = audioControlMaxUs = 0;
    actuatorsTotalUs = actuatorsMaxUs = 0;
    ledEndTotalUs = ledEndMaxUs = 0;
    Serial.println("[CHAIN] Measuring for 3 seconds. Keep audio playing to measure its path.");
    sensor.beginDataReadyMeasurement();
    beginBleMeasurement();
    sound.beginChainMeasurement();
    chainStartedUs = esp_timer_get_time();
    chainMeasurementActive = true;
}

void DebugLogger::recordChainUpdate(int64_t startUs, int64_t motionReadyUs, int64_t audioReadyUs,
                                    int64_t actuatorsReadyUs, bool succeeded) {
    if (!chainMeasurementActive) return;
    if (previousStartUs) {
        const int64_t intervalUs = startUs - previousStartUs;
        ++chainIntervals;
        intervalTotalUs += intervalUs;
        intervalMaxUs = max(intervalMaxUs, intervalUs);
    }
    previousStartUs = startUs;
    if (!succeeded) {
        ++chainFailures;
        return;
    }
    const int64_t motionUs = motionReadyUs - startUs;
    const int64_t audioControlUs = audioReadyUs - motionReadyUs;
    const int64_t actuatorsUs = actuatorsReadyUs - audioReadyUs;
    const int64_t ledEndUs = actuatorsReadyUs - startUs;
    ++chainUpdates;
    motionTotalUs += motionUs;
    motionMaxUs = max(motionMaxUs, motionUs);
    audioControlTotalUs += audioControlUs;
    audioControlMaxUs = max(audioControlMaxUs, audioControlUs);
    actuatorsTotalUs += actuatorsUs;
    actuatorsMaxUs = max(actuatorsMaxUs, actuatorsUs);
    ledEndTotalUs += ledEndUs;
    ledEndMaxUs = max(ledEndMaxUs, ledEndUs);
}

void DebugLogger::finishChainMeasurement(int64_t nowUs) {
    chainMeasurementActive = false;
    const AudioChainStats audio = sound.endChainMeasurement();
    const BleMeasurement ble = endBleMeasurement();
    const Bmi270DataReadyStats gyro = sensor.endDataReadyMeasurement();
    const int64_t elapsedUs = nowUs - chainStartedUs;
    Serial.printf("\n[CHAIN] %.2f s | updates: %u | failures: %u | rate: %.1f updates/s\n",
                  static_cast<double>(elapsedUs) / 1000000.0, chainUpdates, chainFailures,
                  elapsedUs > 0 ? chainUpdates * 1000000.0 / elapsedUs : 0.0);
    if (chainIntervals) {
        Serial.printf("[CHAIN] Update interval: avg %.2f ms | max %.2f ms\n",
                      intervalTotalUs / (1000.0 * chainIntervals), intervalMaxUs / 1000.0);
    }
    if (chainUpdates) {
        Serial.printf("[CHAIN] Motion read + calculation: avg %.2f ms | max %.2f ms\n",
                      motionTotalUs / (1000.0 * chainUpdates), motionMaxUs / 1000.0);
        Serial.printf("[CHAIN] Audio control update:     avg %.2f ms | max %.2f ms\n",
                      audioControlTotalUs / (1000.0 * chainUpdates), audioControlMaxUs / 1000.0);
        Serial.printf("[CHAIN] Actuators incl. LED send: avg %.2f ms | max %.2f ms\n",
                      actuatorsTotalUs / (1000.0 * chainUpdates), actuatorsMaxUs / 1000.0);
        Serial.printf("[CHAIN] Motion start -> LED sent: avg %.2f ms | max %.2f ms\n",
                      ledEndTotalUs / (1000.0 * chainUpdates), ledEndMaxUs / 1000.0);
    } else {
        Serial.println("[CHAIN] No successful motion/actuator updates.");
    }
    if (audio.samples) {
        Serial.printf("[CHAIN] Audio blocks with new motion: %u\n", audio.samples);
        Serial.printf("[CHAIN] Motion start -> DSP start: avg %.2f ms | max %.2f ms\n",
                      audio.renderStartTotalUs / (1000.0 * audio.samples), audio.renderStartMaxUs / 1000.0);
        Serial.printf("[CHAIN] Motion start -> DSP ready: avg %.2f ms | max %.2f ms\n",
                      audio.bufferReadyTotalUs / (1000.0 * audio.samples), audio.bufferReadyMaxUs / 1000.0);
        Serial.printf("[CHAIN] Motion start -> I2S write: avg %.2f ms | max %.2f ms\n",
                      audio.writeReturnTotalUs / (1000.0 * audio.samples), audio.writeReturnMaxUs / 1000.0);
    } else {
        Serial.println("[CHAIN] No audio blocks with motion; enable playback and repeat.");
    }
    Serial.printf("[CHAIN] Gyro data-ready before read: %u ready | %u not ready | %u status errors",
                  gyro.ready, gyro.notReady, gyro.errors);
    if (gyro.errors) Serial.printf(" (first error %d)", gyro.firstError);
    Serial.println();
    if (gyro.ready + gyro.notReady + gyro.errors == 0) {
        Serial.println("[CHAIN] Gyro data-ready unavailable: no status reads.");
    }
    Serial.printf("[CHAIN] Audio write attempts: %u | render deadline misses: %u | render lock busy: %u | I2S failures: %u\n",
                  audio.blocks, audio.renderDeadlineMisses, audio.renderLockBusy, audio.writeFailures);
    if (audio.blocks == 0) {
        Serial.println("[CHAIN] Audio stability unavailable: no completed write attempts.");
    }
    Serial.printf("[CHAIN] BLE connected: %s -> %s | connects: %u | disconnects: %u | unexpected losses: %u\n",
                  ble.connectedAtStart ? "yes" : "no", ble.connectedAtEnd ? "yes" : "no",
                  ble.connections, ble.disconnections, ble.unexpectedLosses);
    Serial.println("[CHAIN] BLE packet loss and actual audio underruns are not measured.");
    Serial.println("[CHAIN] Gyro status is checked before reading; a sample may arrive between checks.");
    Serial.println("[CHAIN] I2S write is not speaker output; LED send excludes visible latch time.");
}

void DebugLogger::printStartupBanner(int resetReason) {
    const char* reasonName = "unknown";
    switch (resetReason) {
    case ESP_RST_POWERON: reasonName = "power-on"; break;
    case ESP_RST_EXT: reasonName = "external reset"; break;
    case ESP_RST_SW: reasonName = "software reset"; break;
    case ESP_RST_PANIC: reasonName = "panic"; break;
    case ESP_RST_INT_WDT: reasonName = "interrupt watchdog"; break;
    case ESP_RST_TASK_WDT: reasonName = "task watchdog"; break;
    case ESP_RST_WDT: reasonName = "watchdog"; break;
    case ESP_RST_DEEPSLEEP: reasonName = "deep sleep"; break;
    case ESP_RST_BROWNOUT: reasonName = "brownout"; break;
    case ESP_RST_SDIO: reasonName = "SDIO reset"; break;
    }
    LOG_PRINTF("[SYSTEM] Reset reason: %d (%s)\n", resetReason, reasonName);
    LOG_PRINTLN("\n\n##################################################################");
    LOG_PRINTLN("           VISIOBALL ESP32-S3 SOUND & DSP BENCHMARK               ");
    LOG_PRINTLN("##################################################################");
}

void DebugLogger::printTaskStarted(const char* taskName, int core, int priority) {
    LOG_PRINTF("[%s] running on Core %d (Priority %d)\n", taskName, core, priority);
}

void DebugLogger::printVolumeChanged(float volumePercent) {
    LOG_PRINTF("\n[AUDIO] Volume changed -> %.0f%%\n", volumePercent);
}

void DebugLogger::printModeChanged(const char* modeName) {
    LOG_PRINTF("\n[AUDIO] Mode changed -> %s\n", modeName);
}

void DebugLogger::togglePrint() {
    printEnabled = !printEnabled;
    LOG_PRINTF("[CMD] Benchmark printing: %s\n", printEnabled ? "ON" : "OFF");
}

void DebugLogger::setPrintEnabled(bool enabled) {
    printEnabled = enabled;
}

void DebugLogger::toggleAutoBlockSize() {
    autoToggleBlockSize = !autoToggleBlockSize;
    LOG_PRINTF("[CMD] Auto toggle block size: %s\n", autoToggleBlockSize ? "ON" : "OFF");
}

void DebugLogger::handleSerialCommands() {
    if (!Serial.available()) return;

    char cmd = (char)Serial.read();
    if (SerialLogging::handleCommand(cmd)) return;

    // 1..9: Select SoundFont by index
    if (cmd >= '1' && cmd <= '9') {
        int sfIndex = cmd - '1';
        if (sfIndex < sound.getSoundFontCount()) {
            if (sound.selectSoundFontIndex(sfIndex)) {
                sound.setEffectType(SoundEffectType::SoundFont);
            } else {
                LOG_PRINTF("[CMD] Unable to load SoundFont at index %d\n", sfIndex + 1);
            }
        } else {
            LOG_PRINTF("[CMD] No SoundFont at index %d (available: 1..%d)\n",
                          sfIndex + 1, sound.getSoundFontCount());
        }
    } else if (cmd == 's' || cmd == 'S') {
        sound.setEffectType(SoundEffectType::SoundFont);
    } else if (cmd == 'd' || cmd == 'D') {
        sound.setEffectType(SoundEffectType::WAV);
    } else if (cmd == 'm' || cmd == 'M') {
        sound.setEffectType(SoundEffectType::Synth);
    } else if (cmd == 'i' || cmd == 'I') {
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
        LOG_PRINTLN("[CMD] INT1 is reserved for motion and deep-sleep wake.");
#else
        dataReadyIntActive = !dataReadyIntActive;
        sensor.enableDataReadyInterrupt(dataReadyIntActive);
#endif
    } else if (cmd == 'r' || cmd == 'R') {
        sound.resetLatencyMax();
        hardwareIsrCounter = 0;
        prevReportedIsrCount = 0;
        LOG_PRINTLN("[CMD] Latency Max and ISR Counter reset!");
    } else if (cmd == '+') {
        float currentVol = sound.getMasterVolume();
        sound.setMasterVolume(currentVol + 10.0f);
    } else if (cmd == '-') {
        float currentVol = sound.getMasterVolume();
        sound.setMasterVolume(currentVol - 10.0f);
    } else if (cmd == 'p' || cmd == 'P') {
        togglePrint();
    } else if (cmd == 't' || cmd == 'T') {
        startChainMeasurement();
    }
}

void DebugLogger::update() {
    uint32_t now = millis();

    // Optional: Auto toggle between 128 and 256 sample buffers every 10 seconds
    if (autoToggleBlockSize && (now - lastBlockSizeSwitchTime >= 10000)) {
        int nextBlockSize = (sound.getBlockSize() == 128) ? 256 : 128;
        sound.setBlockSize(nextBlockSize);
        LOG_PRINTF("\n>>> [BENCHMARK] Switched Buffer Block Size to %d samples <<<\n\n", nextBlockSize);
        lastBlockSizeSwitchTime = now;
    }

    // Process interactive serial commands
    handleSerialCommands();

    if (chainMeasurementActive) {
        const int64_t nowUs = esp_timer_get_time();
        if (nowUs - chainStartedUs >= CHAIN_MEASUREMENT_US) finishChainMeasurement(nowUs);
    }

    // Periodic 1-second benchmark logging
    if (SerialLogging::enabled() && printEnabled && now - lastLogTime >= 1000) {
        BenchmarkStats stats = sound.getStats();

        uint32_t currentIsrTotal = hardwareIsrCounter;
        uint32_t isrInLastSec = currentIsrTotal - prevReportedIsrCount;
        prevReportedIsrCount = currentIsrTotal;

        size_t freeHeap = ESP.getFreeHeap() / 1024;
        size_t freePsram = ESP.getFreePsram() / (1024 * 1024);
        size_t totalPsram = ESP.getPsramSize() / (1024 * 1024);

        const char* modeStr = sound.getEffectType() == SoundEffectType::SoundFont ? "SOUNDFONT" :
                      sound.getEffectType() == SoundEffectType::WAV ? "WAV" :
                      sound.getEffectType() == SoundEffectType::Silent ? "SILENT MODE TRANSITION" :
                      sound.getEffectType() == SoundEffectType::Beep ? "BEEP" : "SYNTH";

        LOG_PRINTLN("==================================================================");
        LOG_PRINTF(" [VISIOBAL AUDIO BENCHMARK]  Mode: %s\n", modeStr);
        LOG_PRINTF(" Buffer: %d samples (Ideal: %lld us) | Vol: %.0f%%\n",
                      stats.blockSize, stats.idealBlockTimeUs, sound.getMasterVolume());
        LOG_PRINTF(" Sample Rate: %.0f Hz | Peak PCM: %d | Avg PCM: %.1f | Stream: %u KB\n",
                      stats.sampleRate, stats.peakPcm, stats.avgPcm, (unsigned)(stats.totalBytesWritten / 1024));
        if (stats.streamElapsedUs > 0) {
            const float framesPerSecond =
                (static_cast<float>(stats.totalBytesWritten) / 4.0f) *
                1000000.0f / static_cast<float>(stats.streamElapsedUs);
            LOG_PRINTF(" I2S write rate: %.0f frames/s over %.2f s (approximate)\n",
                          framesPerSecond, static_cast<double>(stats.streamElapsedUs) / 1000000.0);
        }
        LOG_PRINTF(" Gyro: %.2f rad/s | Synth tone: %.0f Hz | BMI270: %s\n",
                  motion.state().angularSpeed, sound.getSynthFrequency(),
                  sensor.connected() ? "connected" : "disconnected");
        LOG_PRINTF(" WAV Storage: %-12s\n", sound.getWavStorage());
        LOG_PRINTF(" WAV Load: %s\n", sound.getWavLoadLog());
        LOG_PRINTF(" Hardware INT1 Pulses: Total: %u | Last Second: %u (%s)\n",
                      currentIsrTotal, isrInLastSec, dataReadyIntActive ? "Continuous Data-Ready" : "Motion-Triggered");
        LOG_PRINTLN("------------------------------------------------------------------");

        // Latency Metrics
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
        LOG_PRINTLN(" Legacy interrupt latency unavailable on DevKit; send T for chain timing.");
#else
        LOG_PRINTF(" Latency Avg:         %-6lld us  |  Latency Max:         %-6lld us\n",
                      stats.latencyAvgUs, stats.latencyMaxUs);
        LOG_PRINTF("   -> Interrupt -> AudioStart:   %-6lld us\n", stats.lastIsrToStartUs);
        LOG_PRINTF("   -> AudioStart -> FirstBuffer: %-6lld us\n", stats.lastStartToBufUs);
        LOG_PRINTF("   -> Interrupt -> FirstBuffer:  %-6lld us\n", stats.lastTotalLatencyUs);
#endif
        LOG_PRINTLN("------------------------------------------------------------------");

        // DSP Block Execution Metrics
        LOG_PRINTF(" Block Time Avg:      %-6lld us  |  Block Time Max:      %-6lld us\n",
                      stats.blockDurationAvgUs, stats.blockDurationMaxUs);
        LOG_PRINTF(" DSP CPU Load Est:    %5.1f %%    |  Render deadline misses: %u\n",
                      stats.cpuLoadPercent, stats.underruns);
        LOG_PRINTLN("------------------------------------------------------------------");

        // Memory Status
        LOG_PRINTF(" Free Internal Heap:  %u KB     |  Free PSRAM:          %u MB / %u MB\n",
                      (unsigned)freeHeap, (unsigned)freePsram, (unsigned)totalPsram);
        LOG_PRINT(" [KEYS] SF2s: ");
        for (int i = 0; i < sound.getSoundFontCount(); i++) {
            LOG_PRINTF("'%d'=%s  ", i + 1, sound.getSoundFontName(i));
        }
        LOG_PRINTLN("| 's'=SoundFont | 'd'=WAV | 'm'=Synth | 'i'=INT | 'r'=Reset | 'p'=Benchmark | 't'=Chain | 'l'=Logging");
        LOG_PRINTLN("==================================================================\n");

        sound.resetPeriodicStats();
        lastLogTime = now;
    }
}
#endif
