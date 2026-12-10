#pragma once

#include "BatteryLevelMeter.h"
#include "../configuration/config.h"

class IMotion;

enum class MotionInterruptResult { Unchanged, Fault, Restored };

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
class DevKitBatteryLevelMeter final : public BatteryLevelMeter {
public:
  explicit DevKitBatteryLevelMeter(uint8_t pin) : pin_(pin) {}
  bool readLevel(uint8_t &percent) override;
  bool readVoltage(uint16_t &millivolts) override;

private:
  uint8_t pin_;
};
#endif

class Energy {
public:
  Energy() = default;
  explicit Energy(BatteryLevelMeter &batteryLevelMeter);

  bool getBatteryLevel(uint8_t &percent);
  bool getCachedBatteryLevel(uint8_t &percent, uint32_t now);
  void updateChargingStatus(uint32_t now);
  bool chargingStatusAvailable() const { return chargingStatusAvailable_; }
  bool isCharging() const { return charging_; }
  bool isBatteryFull() const { return batteryFull_; }
  bool updateBleConnection(bool connected, bool unexpectedlyLost, uint32_t now);
  void setPowerSavingEnabled(bool enabled, uint32_t now);
  void recordActivity(uint32_t now);
  bool shouldSleep(uint32_t now) const;
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  void beginLoadPower();
  void updateLoadPower(bool lightActive, bool audioActive);
#endif
  void beginMotionMonitoring(uint32_t now, uint32_t interruptCount);
  MotionInterruptResult updateMotionInterrupt(IMotion &source, uint32_t interruptCount,
                                               bool pinHigh, uint32_t now);
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  bool enterDeepSleep(uint8_t wakePin);
#endif

private:
  BatteryLevelMeter *batteryLevelMeter_ = nullptr;
  bool bleConnected_ = false;
  bool bleUnexpectedlyLost_ = false;
  bool powerSavingEnabled_ = false;
  uint32_t lastActivityMs_ = 0;
  uint32_t lastBatteryReadMs_ = 0;
  uint8_t cachedBatteryLevel_ = 0;
  bool batteryRead_ = false;
  bool batteryAvailable_ = false;
  uint32_t lastChargingAttemptMs_ = 0;
  uint32_t lastChargingSampleMs_ = 0;
  uint16_t lastChargingVoltageMv_ = 0;
  uint8_t risingVoltageIntervals_ = 0;
  uint8_t stableFullIntervals_ = 0;
  uint8_t fallingChargeIntervals_ = 0;
  bool chargingSampled_ = false;
  bool hasChargingVoltageSample_ = false;
  bool chargingStatusAvailable_ = false;
  bool charging_ = false;
  bool batteryFull_ = false;
  uint32_t observedInterrupts_ = 0;
  uint32_t lastInterruptRetry_ = 0;
  bool motionInterruptHealthy_ = true;
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  bool loadPowerEnabled_ = false;
#endif
};
