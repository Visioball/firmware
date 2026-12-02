#pragma once

#include <stdint.h>
#include <stddef.h>

#include "interfaces/ILightEffect.h"
#include "actuators/light/Color.h"

class ChargingFlow : public ILightEffect {
public:
  static constexpr uint32_t STARTUP_BATTERY_DURATION_MS = 500;
  static Color startupBatteryColor(size_t ledId, uint8_t percent, uint32_t elapsedMs);
  void setFrameTime(uint32_t timeMs);
  void setCharging(bool charging) { charging_ = charging; }
  void setNfcIndicator(bool enabled) { nfcIndicatorEnabled_ = enabled; }
  bool update(LED &led, const Spatial &spatial, const MotionState &motion) const override;

private:
  uint32_t frameTimeMs_ = 0;
  bool charging_ = false;
  bool nfcIndicatorEnabled_ = false;
};
