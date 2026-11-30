#pragma once

#include <stdint.h>

#include "interfaces/ILightEffect.h"

class ChargingFlow : public ILightEffect {
public:
  void setFrameTime(uint32_t timeMs) { frameTimeMs_ = timeMs; }
  bool update(LED &led, const Spatial &spatial) const override;

private:
  uint32_t frameTimeMs_ = 0;
};
