#pragma once

#include <stdint.h>
#include "interfaces/ILightEffect.h"

class ChargingFlow : public ILightEffect {
public:
  void setFrameTime(uint32_t timeMs);
  void setCharging(bool charging) { charging_ = charging; }
  void setNfcIndicator(bool enabled) { nfcIndicatorEnabled_ = enabled; }
  bool update(LED &led, const Spatial &spatial, const MotionState &motion) const override;

private:
  uint32_t frameTimeMs_ = 0;
  bool charging_ = false;
  bool nfcIndicatorEnabled_ = false;
};
