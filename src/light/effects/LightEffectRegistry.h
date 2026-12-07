#pragma once

#include "ChargingFlow.h"
#include "HorizontalSplit.h"
#include "LavaGlow.h"
#include "SingleLED.h"
#include "Solid.h"
#include "light/LightSettings.h"

class LightEffectRegistry {
public:
  LightEffectRegistry(const Vector3 *positions, size_t count);
  LightEffectRegistry(const LightEffectRegistry &) = delete;
  LightEffectRegistry &operator=(const LightEffectRegistry &) = delete;

  ILightEffect *configure(const LightSettings &settings);
  ILightEffect &chargingEffect() { return chargingFlow_; }
  void updateStatus(bool charging, uint32_t now);

private:
  HorizontalSplit horizontalSplit_;
  ChargingFlow chargingFlow_;
  Solid solid_;
  LavaGlow lavaGlow_;
  SingleLED singleLED_;
};
