#include "Energy.h"
#include "../interfaces/IMotionInterrupt.h"

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
#include <Arduino.h>
#include <esp_sleep.h>
#include "debug/SerialLogging.h"
#endif

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
bool DevKitBatteryLevelMeter::readLevel(uint8_t &percent) {
  constexpr uint32_t SAMPLE_COUNT = 32;
  constexpr uint32_t MIN_BATTERY_MILLIVOLTS = 2000;
  constexpr uint32_t MAX_BATTERY_MILLIVOLTS = 4500;

  pinMode(pin_, INPUT);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  analogReadMilliVolts(pin_);

  uint64_t adcMillivoltsSum = 0;
  for (uint32_t sample = 0; sample < SAMPLE_COUNT; ++sample) {
    adcMillivoltsSum += analogReadMilliVolts(pin_);
    delayMicroseconds(100);
  }
  const uint32_t adcMillivolts = adcMillivoltsSum / SAMPLE_COUNT;
  const uint32_t dividerRatioNumerator = Config::Energy::BATTERY_DIVIDER_TOP_OHMS +
                                        Config::Energy::BATTERY_DIVIDER_BOTTOM_OHMS;
  const uint32_t batteryMillivolts = static_cast<uint32_t>(
      (static_cast<uint64_t>(adcMillivolts) * dividerRatioNumerator +
       Config::Energy::BATTERY_DIVIDER_BOTTOM_OHMS / 2) /
      Config::Energy::BATTERY_DIVIDER_BOTTOM_OHMS);
  if (batteryMillivolts < MIN_BATTERY_MILLIVOLTS ||
      batteryMillivolts > MAX_BATTERY_MILLIVOLTS) {
    LOG_PRINTF("[BATTERY] D9/GPIO%u: ADC %u mV, battery %u mV; outside valid range\n",
               static_cast<unsigned int>(pin_), static_cast<unsigned int>(adcMillivolts),
               static_cast<unsigned int>(batteryMillivolts));
    return false;
  }

  percent = BatteryLevelMeter::estimateSingleCellPercent(batteryMillivolts);
  LOG_PRINTF("[BATTERY] D9/GPIO%u: ADC %u mV, battery %u mV, %u%%\n",
             static_cast<unsigned int>(pin_), static_cast<unsigned int>(adcMillivolts),
             static_cast<unsigned int>(batteryMillivolts),
             static_cast<unsigned int>(percent));
  return true;
}
#endif

Energy::Energy(BatteryLevelMeter &batteryLevelMeter)
    : batteryLevelMeter_(&batteryLevelMeter) {}

bool Energy::getBatteryLevel(uint8_t &percent) {
  uint8_t measuredPercent = 0;
  if (!batteryLevelMeter_ || !batteryLevelMeter_->readLevel(measuredPercent) ||
      measuredPercent > 100) {
    return false;
  }
  percent = measuredPercent;
  return true;
}

bool Energy::getCachedBatteryLevel(uint8_t &percent, uint32_t now) {
  if (!batteryRead_ || static_cast<uint32_t>(now - lastBatteryReadMs_) >= Config::Energy::BATTERY_REFRESH_MS) {
    batteryAvailable_ = getBatteryLevel(cachedBatteryLevel_);
    lastBatteryReadMs_ = now;
    batteryRead_ = true;
  }
  if (!batteryAvailable_) return false;
  percent = cachedBatteryLevel_;
  return true;
}

bool Energy::updateBleConnection(bool connected, bool unexpectedlyLost, uint32_t now) {
  unexpectedlyLost = !connected && unexpectedlyLost;
  if (bleConnected_ == connected && bleUnexpectedlyLost_ == unexpectedlyLost) return false;
  if (unexpectedlyLost && !bleUnexpectedlyLost_) recordActivity(now);
  bleConnected_ = connected;
  bleUnexpectedlyLost_ = unexpectedlyLost;
  return true;
}

void Energy::setPowerSavingEnabled(bool enabled, uint32_t now) {
  powerSavingEnabled_ = enabled;
  recordActivity(now);
}

void Energy::recordActivity(uint32_t now) {
  lastActivityMs_ = now;
}

bool Energy::shouldSleep(uint32_t now) const {
  const uint32_t timeout = bleUnexpectedlyLost_ ? Config::Energy::LOST_CONNECTION_INACTIVITY_MS
                                                : Config::Energy::INACTIVITY_MS;
  return powerSavingEnabled_ && !bleConnected_ && motionInterruptHealthy_ &&
         static_cast<uint32_t>(now - lastActivityMs_) >= timeout;
}

void Energy::beginMotionMonitoring(uint32_t now, uint32_t interruptCount) {
  observedInterrupts_ = interruptCount;
  motionInterruptHealthy_ = true;
  lastInterruptRetry_ = now;
  setPowerSavingEnabled(true, now);
}

MotionInterruptResult Energy::updateMotionInterrupt(IMotionInterrupt &source, uint32_t interruptCount,
                                                    bool pinHigh, uint32_t now) {
  if (interruptCount != observedInterrupts_ || pinHigh) {
    observedInterrupts_ = interruptCount;
    recordActivity(now);
  }
  if (motionInterruptHealthy_ && pinHigh && !source.clearMotionInterrupt()) {
    motionInterruptHealthy_ = false;
    lastInterruptRetry_ = now;
    return MotionInterruptResult::Fault;
  } else if (!motionInterruptHealthy_ &&
             static_cast<uint32_t>(now - lastInterruptRetry_) >= Config::Energy::INTERRUPT_RETRY_MS) {
    lastInterruptRetry_ = now;
    if (source.clearMotionInterrupt()) {
      motionInterruptHealthy_ = true;
      recordActivity(now);
      return MotionInterruptResult::Restored;
    }
  }
  return MotionInterruptResult::Unchanged;
}

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
bool Energy::enterDeepSleep(uint8_t wakePin) {
  const esp_err_t result = esp_sleep_enable_ext1_wakeup_io(
      UINT64_C(1) << wakePin, ESP_EXT1_WAKEUP_ANY_HIGH);
  if (result != ESP_OK) {
    LOG_PRINTF("[ENERGY] Cannot configure deep-sleep wake: %s\n", esp_err_to_name(result));
    return false;
  }
  LOG_PRINTF("[ENERGY] Entering deep sleep; motion wake on GPIO %u\n", wakePin);
  LOG_FLUSH();
  esp_deep_sleep_start();
}
#endif
