#include "Energy.h"
#include "../interfaces/IMotion.h"

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include "debug/SerialLogging.h"
#endif

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
namespace {
bool readBatteryVoltage(uint8_t pin, uint16_t &adcMillivolts, uint16_t &batteryMillivolts) {
  constexpr uint32_t SAMPLE_COUNT = 32;
  constexpr uint32_t MIN_BATTERY_MILLIVOLTS = 2000;
  constexpr uint32_t MAX_BATTERY_MILLIVOLTS = 4500;

  pinMode(pin, INPUT);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  analogReadMilliVolts(pin);

  uint64_t adcMillivoltsSum = 0;
  for (uint32_t sample = 0; sample < SAMPLE_COUNT; ++sample) {
    adcMillivoltsSum += analogReadMilliVolts(pin);
    delayMicroseconds(100);
  }
  const uint32_t adcReading = adcMillivoltsSum / SAMPLE_COUNT;
  const uint32_t dividerRatioNumerator = Config::Energy::BATTERY_DIVIDER_TOP_OHMS +
                                        Config::Energy::BATTERY_DIVIDER_BOTTOM_OHMS;
  const uint32_t batteryReading = static_cast<uint32_t>(
      (static_cast<uint64_t>(adcReading) * dividerRatioNumerator +
       Config::Energy::BATTERY_DIVIDER_BOTTOM_OHMS / 2) /
      Config::Energy::BATTERY_DIVIDER_BOTTOM_OHMS);
  if (batteryReading < MIN_BATTERY_MILLIVOLTS ||
      batteryReading > MAX_BATTERY_MILLIVOLTS) {
    LOG_PRINTF("[BATTERY] D9/GPIO%u: ADC %u mV, battery %u mV; outside valid range\n",
               static_cast<unsigned int>(pin), static_cast<unsigned int>(adcReading),
               static_cast<unsigned int>(batteryReading));
    return false;
  }

  adcMillivolts = static_cast<uint16_t>(adcReading);
  batteryMillivolts = static_cast<uint16_t>(batteryReading);
  return true;
}
}

bool DevKitBatteryLevelMeter::readVoltage(uint16_t &millivolts) {
  uint16_t adcMillivolts = 0;
  return readBatteryVoltage(pin_, adcMillivolts, millivolts);
}

bool DevKitBatteryLevelMeter::readLevel(uint8_t &percent) {
  uint16_t adcMillivolts = 0;
  uint16_t batteryMillivolts = 0;
  if (!readBatteryVoltage(pin_, adcMillivolts, batteryMillivolts)) return false;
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

void Energy::updateChargingStatus(uint32_t now) {
  if (chargingSampled_ &&
      static_cast<uint32_t>(now - lastChargingAttemptMs_) <
          Config::Energy::CHARGING_SAMPLE_INTERVAL_MS) {
    return;
  }
  chargingSampled_ = true;
  lastChargingAttemptMs_ = now;

  uint16_t voltageMv = 0;
  if (!batteryLevelMeter_ || !batteryLevelMeter_->readVoltage(voltageMv)) {
    chargingStatusAvailable_ = false;
    hasChargingVoltageSample_ = false;
    risingVoltageIntervals_ = 0;
    stableFullIntervals_ = 0;
    fallingChargeIntervals_ = 0;
    charging_ = false;
    batteryFull_ = false;
    return;
  }
  chargingStatusAvailable_ = true;

  if (!hasChargingVoltageSample_) {
    hasChargingVoltageSample_ = true;
    lastChargingVoltageMv_ = voltageMv;
    lastChargingSampleMs_ = now;
    return;
  }

  const uint32_t elapsedMs = static_cast<uint32_t>(now - lastChargingSampleMs_);
  if (elapsedMs == 0) return;
  const int32_t voltageDeltaMv = static_cast<int32_t>(voltageMv) - lastChargingVoltageMv_;
  const int32_t riseRateMvPerMinute = static_cast<int32_t>(
      static_cast<int64_t>(voltageDeltaMv) * 60000 / elapsedMs);
  const bool voltageRising = riseRateMvPerMinute >=
                             Config::Energy::CHARGING_RISE_MV_PER_MINUTE;

  if (batteryFull_ && voltageMv < Config::Energy::FULL_RECOVERY_MILLIVOLTS) {
    batteryFull_ = false;
    stableFullIntervals_ = 0;
  }

  if (voltageMv >= Config::Energy::FULL_BATTERY_MILLIVOLTS && !voltageRising) {
    if (stableFullIntervals_ < Config::Energy::FULL_STABLE_INTERVALS) {
      ++stableFullIntervals_;
    }
  } else {
    stableFullIntervals_ = 0;
  }

  if (stableFullIntervals_ >= Config::Energy::FULL_STABLE_INTERVALS) {
    batteryFull_ = true;
    charging_ = false;
    risingVoltageIntervals_ = 0;
    fallingChargeIntervals_ = 0;
  } else if (!batteryFull_) {
    if (voltageRising) {
      if (risingVoltageIntervals_ < Config::Energy::CHARGING_CONFIRM_INTERVALS) {
        ++risingVoltageIntervals_;
      }
      fallingChargeIntervals_ = 0;
      if (risingVoltageIntervals_ >= Config::Energy::CHARGING_CONFIRM_INTERVALS) {
        charging_ = true;
      }
    } else {
      risingVoltageIntervals_ = 0;
      if (charging_ &&
          fallingChargeIntervals_ < Config::Energy::CHARGING_CONFIRM_INTERVALS) {
        ++fallingChargeIntervals_;
        if (fallingChargeIntervals_ >= Config::Energy::CHARGING_CONFIRM_INTERVALS) {
          charging_ = false;
        }
      }
    }
  }

  lastChargingVoltageMv_ = voltageMv;
  lastChargingSampleMs_ = now;
}

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
void Energy::beginLoadPower() {
  digitalWrite(Config::Pins::LOAD_MOSFET, HIGH);
  pinMode(Config::Pins::LOAD_MOSFET, OUTPUT);
  const esp_err_t holdResult =
      gpio_hold_dis(static_cast<gpio_num_t>(Config::Pins::LOAD_MOSFET));
  if (holdResult != ESP_OK) {
    LOG_PRINTF("[ENERGY] Cannot release load MOSFET GPIO hold: %s\n",
               esp_err_to_name(holdResult));
  }
  gpio_deep_sleep_hold_dis();
  loadPowerEnabled_ = false;
}

void Energy::updateLoadPower(bool lightActive, bool audioActive) {
  const bool shouldEnable = lightActive || audioActive;
  if (shouldEnable == loadPowerEnabled_) return;
  digitalWrite(Config::Pins::LOAD_MOSFET, shouldEnable ? LOW : HIGH);
  loadPowerEnabled_ = shouldEnable;
}
#endif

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
  percent = batteryFull_ ? 100 : cachedBatteryLevel_;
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

MotionInterruptResult Energy::updateMotionInterrupt(IMotion &source, uint32_t interruptCount,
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
  updateLoadPower(false, false);
  const esp_err_t holdResult =
      gpio_hold_en(static_cast<gpio_num_t>(Config::Pins::LOAD_MOSFET));
  if (holdResult != ESP_OK) {
    LOG_PRINTF("[ENERGY] Cannot hold load MOSFET GPIO during deep sleep: %s\n",
               esp_err_to_name(holdResult));
    return false;
  }
  gpio_deep_sleep_hold_en();
  LOG_PRINTF("[ENERGY] Entering deep sleep; motion wake on GPIO %u\n", wakePin);
  LOG_FLUSH();
  esp_deep_sleep_start();
  return true;
}
#endif
