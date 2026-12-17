#include "OtaAccessPoint.h"

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include "debug/SerialLogging.h"
#include "../configuration/config.h"

namespace {
constexpr uint8_t REQUIRED_STABLE_SAMPLES = 3;
constexpr uint32_t SAMPLE_INTERVAL_MS = 100;

bool accessPointActive = false;
bool stableChargerPresent = false;
bool lastChargerSample = false;
uint8_t stableSampleCount = 0;
uint32_t lastChargerSampleAt = 0;
uint32_t lastStartAttemptAt = 0;
uint32_t chargerDisconnectAt = 0;
bool disconnectGraceActive = false;
enum class ControlMode { Automatic, Enabled, Disabled };
ControlMode controlMode = ControlMode::Automatic;

bool startAccessPoint() {
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  const IPAddress address(192, 168, 4, 1);
  if (!WiFi.softAPConfig(address, address, IPAddress(255, 255, 255, 0)) ||
      !WiFi.softAP(Config::Ota::ACCESS_POINT_SSID)) {
    LOG_PRINTLN("[OTA] Could not start access point");
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    return false;
  }

  ArduinoOTA.setHostname("visioball-ota");
  ArduinoOTA.setMdnsEnabled(false);
  ArduinoOTA.onStart([]() {
    LOG_PRINTF("[OTA] Starting %s upload\n",
               ArduinoOTA.getCommand() == U_SPIFFS ? "filesystem" : "firmware");
  });
  ArduinoOTA.onEnd([]() { LOG_PRINTLN("[OTA] Upload complete; restarting"); });
  ArduinoOTA.onError([](ota_error_t error) {
    LOG_PRINTF("[OTA] Upload failed with error %u\n", static_cast<unsigned int>(error));
  });
  ArduinoOTA.begin();

  accessPointActive = true;
  LOG_PRINTF("[OTA] Access point %s ready at %s\n",
             Config::Ota::ACCESS_POINT_SSID, WiFi.softAPIP().toString().c_str());
  return true;
}

void stopAccessPoint() {
  ArduinoOTA.end();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  accessPointActive = false;
  LOG_PRINTLN("[OTA] Access point stopped");
}
}

namespace OtaAccessPoint {
void begin() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  lastChargerSample = digitalRead(Config::Pins::CHARGING_DETECT) == HIGH;
  stableSampleCount = 1;
  lastChargerSampleAt = millis();
  disconnectGraceActive = false;
  controlMode = ControlMode::Automatic;
}

void setEnabled(bool enabled) {
  controlMode = enabled ? ControlMode::Enabled : ControlMode::Disabled;
  disconnectGraceActive = false;
  if (enabled && !accessPointActive) {
    lastStartAttemptAt = millis() - Config::Ota::RETRY_INTERVAL_MS;
  }
}

void update() {
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastChargerSampleAt) >= SAMPLE_INTERVAL_MS) {
    lastChargerSampleAt = now;
    const bool sample = digitalRead(Config::Pins::CHARGING_DETECT) == HIGH;
    if (sample == lastChargerSample) {
      if (stableSampleCount < REQUIRED_STABLE_SAMPLES) ++stableSampleCount;
    } else {
      lastChargerSample = sample;
      stableSampleCount = 1;
    }

    if (stableSampleCount >= REQUIRED_STABLE_SAMPLES) {
      stableChargerPresent = sample;
    }
  }

  if (controlMode == ControlMode::Disabled) {
    if (accessPointActive) stopAccessPoint();
  } else if (controlMode == ControlMode::Enabled || stableChargerPresent) {
    disconnectGraceActive = false;
    if (!accessPointActive &&
        static_cast<uint32_t>(now - lastStartAttemptAt) >= Config::Ota::RETRY_INTERVAL_MS) {
      lastStartAttemptAt = now;
      if (!startAccessPoint() && controlMode == ControlMode::Enabled) {
        controlMode = ControlMode::Disabled;
      }
    }
  } else if (accessPointActive) {
    if (!disconnectGraceActive) {
      chargerDisconnectAt = now;
      disconnectGraceActive = true;
      LOG_PRINTLN("[OTA] Charger disconnected; keeping access point for 60 seconds");
    } else if (static_cast<uint32_t>(now - chargerDisconnectAt) >=
               Config::Ota::DISCONNECT_GRACE_MS) {
      stopAccessPoint();
      disconnectGraceActive = false;
    }
  }

  if (accessPointActive) ArduinoOTA.handle();
}

bool active() {
  return accessPointActive;
}

void confirmBoot() {
#ifdef CONFIG_APP_ROLLBACK_ENABLE
  const esp_partition_t *runningPartition = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (runningPartition &&
      esp_ota_get_state_partition(runningPartition, &state) == ESP_OK &&
      state == ESP_OTA_IMG_PENDING_VERIFY) {
    const esp_err_t result = esp_ota_mark_app_valid_cancel_rollback();
    if (result != ESP_OK) {
      LOG_PRINTF("[OTA] Could not confirm firmware: %s\n", esp_err_to_name(result));
      return;
    }
    LOG_PRINTLN("[OTA] Firmware startup verified");
  }
#endif
}
}

#ifdef CONFIG_APP_ROLLBACK_ENABLE
extern "C" bool verifyRollbackLater(void) {
  return true;
}
#endif
#endif
