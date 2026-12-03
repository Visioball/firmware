#pragma once

#include "BatteryLevelMeter.h"
#include "../configuration/config.h"

class IMotionInterrupt;

enum class MotionInterruptResult { Unchanged, Fault, Restored };

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
class DevKitBatteryLevelMeter final : public BatteryLevelMeter {
public:
  explicit DevKitBatteryLevelMeter(uint8_t pin) : pin_(pin) {}
  bool readLevel(uint8_t &percent) override;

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
  bool updateBleConnection(bool connected, bool unexpectedlyLost, uint32_t now);
  void setPowerSavingEnabled(bool enabled, uint32_t now);
  void recordActivity(uint32_t now);
  bool shouldSleep(uint32_t now) const;
  void beginMotionMonitoring(uint32_t now, uint32_t interruptCount);
  MotionInterruptResult updateMotionInterrupt(IMotionInterrupt &source, uint32_t interruptCount,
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
  uint32_t observedInterrupts_ = 0;
  uint32_t lastInterruptRetry_ = 0;
  bool motionInterruptHealthy_ = true;
};
