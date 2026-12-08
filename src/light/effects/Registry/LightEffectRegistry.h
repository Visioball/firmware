#pragma once

#include "light/effects/ChargingFlow.h"
#include "light/effects/HorizontalSplit.h"
#include "light/effects/LavaGlow.h"
#include "light/effects/Solid.h"
#include "light/LightSettings.h"

class LightEffectRegistry {
public:
  LightEffectRegistry() = default;
  LightEffectRegistry(const LightEffectRegistry &) = delete;
  LightEffectRegistry &operator=(const LightEffectRegistry &) = delete;

  ILightEffect *selectEffect(const LightSettings &settings);
  ILightEffect &getChargingEffect() { return chargingFlow_; }
  void updateStatus(bool charging, uint32_t now);

private:
  HorizontalSplit horizontalSplit_;
  ChargingFlow chargingFlow_;
  Solid solid_{Color{}};
  LavaGlow lavaGlow_;
};
