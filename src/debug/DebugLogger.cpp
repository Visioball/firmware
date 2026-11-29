#include "DebugLogger.h"
#include "../SerialLogging.h"
#include "../actuators/sound/Sound.h"
#include "../sensors/Bmi270Sensor.h"
#include <esp_heap_caps.h>
#include <esp_system.h>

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

void DebugLogger::printFileSystemMountFailed() {
    LOG_PRINTLN("[SYSTEM] LittleFS mount failed, formatting...");
}

void DebugLogger::printFileSystemFailure() {
    LOG_PRINTLN("[SYSTEM] FATAL: LittleFS unavailable!");
}

void DebugLogger::printFileSystemReady(size_t usedBytes, size_t totalBytes) {
    LOG_PRINTF("[SYSTEM] LittleFS mounted: %u KB used / %u KB total\n",
                  (unsigned)(usedBytes / 1024), (unsigned)(totalBytes / 1024));
}

void DebugLogger::printMissingAudioTrack(const char* path) {
    LOG_PRINTF("[SYSTEM] WARNING: %s not found! Run 'pio run -t uploadfs'\n", path);
}

void DebugLogger::printAudioInitializationFailed() {
    LOG_PRINTLN("[SYSTEM] FATAL: Audio Engine initialization failed!");
}

void DebugLogger::printSoundFontStatus(int count) {
    if (count > 0) {
        LOG_PRINTLN("[SYSTEM] SoundFonts ready; select via BLE or serial keys 1..9.");
    } else {
        LOG_PRINTLN("[SYSTEM] WARNING: No SoundFont (.sf2) files found on LittleFS!");
    }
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
        sound.setEffectType(SoundEffectType::WavDSP);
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
                      sound.getEffectType() == SoundEffectType::WavDSP ? "WAV DSP" :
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
                  sensor.audioSample().angularSpeed, sound.getSynthFrequency(),
                  sensor.connected() ? "connected" : "disconnected");
        LOG_PRINTF(" WAV Storage: %-12s\n", sound.getWavStorage());
        LOG_PRINTF(" WAV Load: %s\n", sound.getWavLoadLog());
        LOG_PRINTF(" Hardware INT1 Pulses: Total: %u | Last Second: %u (%s)\n",
                      currentIsrTotal, isrInLastSec, dataReadyIntActive ? "Continuous Data-Ready" : "Motion-Triggered");
        LOG_PRINTLN("------------------------------------------------------------------");

        // Latency Metrics
        LOG_PRINTF(" Latency Avg:         %-6lld us  |  Latency Max:         %-6lld us\n",
                      stats.latencyAvgUs, stats.latencyMaxUs);
        LOG_PRINTF("   -> Interrupt -> AudioStart:   %-6lld us\n", stats.lastIsrToStartUs);
        LOG_PRINTF("   -> AudioStart -> FirstBuffer: %-6lld us\n", stats.lastStartToBufUs);
        LOG_PRINTF("   -> Interrupt -> FirstBuffer:  %-6lld us\n", stats.lastTotalLatencyUs);
        LOG_PRINTLN("------------------------------------------------------------------");

        // DSP Block Execution Metrics
        LOG_PRINTF(" Block Time Avg:      %-6lld us  |  Block Time Max:      %-6lld us\n",
                      stats.blockDurationAvgUs, stats.blockDurationMaxUs);
        LOG_PRINTF(" DSP CPU Load Est:    %5.1f %%    |  Audio Underruns:     %u\n",
                      stats.cpuLoadPercent, stats.underruns);
        LOG_PRINTLN("------------------------------------------------------------------");

        // Memory Status
        LOG_PRINTF(" Free Internal Heap:  %u KB     |  Free PSRAM:          %u MB / %u MB\n",
                      (unsigned)freeHeap, (unsigned)freePsram, (unsigned)totalPsram);
        LOG_PRINT(" [KEYS] SF2s: ");
        for (int i = 0; i < sound.getSoundFontCount(); i++) {
            LOG_PRINTF("'%d'=%s  ", i + 1, sound.getSoundFontName(i));
        }
        LOG_PRINTLN("| 's'=SoundFont | 'd'=WavDSP | 'm'=Synth | 'i'=INT | 'r'=Reset | 'p'=Benchmark | 'l'=Logging");
        LOG_PRINTLN("==================================================================\n");

        sound.resetPeriodicStats();
        lastLogTime = now;
    }
}
