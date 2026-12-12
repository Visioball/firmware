#pragma once

#include "light/effects/ChargingFlow.h"
#include "light/effects/HorizontalSplit.h"
#include "light/effects/LavaGlow.h"
#include "light/effects/Solid.h"
#include "light/effects/StartupBatteryEffect.h"
#include "light/LightSettings.h"

class LightEffectRegistry {
public:
  LightEffectRegistry() = default;
  LightEffectRegistry(const LightEffectRegistry &) = delete;
  LightEffectRegistry &operator=(const LightEffectRegistry &) = delete;

  ILightEffect *selectEffect(const LightSettings &settings);

  //Non selectable effects by user
  ILightEffect &getChargingEffect() { return chargingFlow_; }
  StartupBatteryEffect &getStartupBatteryEffect() { return startupBattery_; }
  const StartupBatteryEffect &getStartupBatteryEffect() const { return startupBattery_; }

  void updateStatus(bool charging, uint32_t now);

private:
  HorizontalSplit horizontalSplit_;
  ChargingFlow chargingFlow_;
  StartupBatteryEffect startupBattery_;
  Solid solid_{Color{}};
  LavaGlow lavaGlow_;
};
