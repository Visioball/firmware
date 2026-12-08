#include <Arduino.h>
#include "config/app_config.h"
#include "hardware/hardware_diagnostics.h"
#include "hardware/bus_manager.h"
#include "led/led_strip.h"
#include "led/status_led.h"
#include "wifi/wifi_service.h"
#include "ble/ble_service.h"
#include "ble/game_storage.h"

void setup() {
    Serial.begin(AppConfig::SERIAL_BAUD_RATE);
    const unsigned long serialStart = millis();
    while (!Serial && (millis() - serialStart < 2000)) {
        delay(10);
    }

    delay(AppConfig::STARTUP_DELAY_MS);

    runHardwareDiagnostics();
    initBuses();
    initStatusLed();
    initLedStrip();
    initGameStorage();
    initWiFi();
    initBle();

    Serial.println("\n[ESP32-S3-TEST] All modules initialized. Entering main loop...\n");
}

void handleCommand(const String& command) {
    Serial.printf("[Main] Handling command: %s\n", command.c_str());

    if (command == "LED_ON") {
        updateBleStatus("{\"event\":\"led\",\"state\":\"on\"}");
    } else if (command == "LED_OFF") {
        updateBleStatus("{\"event\":\"led\",\"state\":\"off\"}");
    } else {
        updateBleStatus("{\"event\":\"unknown_command\"}");
    }
}

void handleGameTransfer() {
    String gameJson;
    GameRxStatus rx = pollGameRx(gameJson);

    if (rx == GameRxStatus::None) return;

    if (rx == GameRxStatus::Complete) {
        String id;
        if (saveGame(gameJson, id)) {
            updateBleStatus("{\"event\":\"game_saved\",\"id\":\"" + id + "\"}");
        } else {
            updateBleStatus("{\"event\":\"game_error\",\"reason\":\"invalid_json\"}");
        }
    } else if (rx == GameRxStatus::TooLarge) {
        updateBleStatus("{\"event\":\"game_error\",\"reason\":\"too_large\"}");
    } else {
        updateBleStatus("{\"event\":\"game_error\",\"reason\":\"length_mismatch\"}");
    }
}

void loop() {
    updateStatusLed();
    runLedChase(CRGB::White, AppConfig::Led::DEFAULT_BRIGHT, AppConfig::Led::CHASE_DELAY_MS);

    if (hasNewCommand()) {
        handleCommand(getLastCommand());
    }

    handleGameTransfer();
}