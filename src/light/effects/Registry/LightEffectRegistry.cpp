#include "LightEffectRegistry.h"

ILightEffect *LightEffectRegistry::selectEffect(const LightSettings &settings) {
  const Color color{settings.red, settings.green, settings.blue, 0};
  switch (settings.effect) {
  case LightEffectType::HorizontalSplit:
    horizontalSplit_.setTopColor(color); // setting of botom color is now not done
    return &horizontalSplit_;
  case LightEffectType::Solid:
    solid_.setColor(color);
    return &solid_;
  case LightEffectType::LavaGlow:
    return &lavaGlow_;
  }
  return nullptr;
}

void LightEffectRegistry::updateStatus(bool charging, uint32_t now) {
  chargingFlow_.setFrameTime(now);
  chargingFlow_.setCharging(charging);
  lavaGlow_.setFrameTime(now);
  startupBattery_.setFrameTime(now);
}
