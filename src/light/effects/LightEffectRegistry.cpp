#include "LightEffectRegistry.h"

LightEffectRegistry::LightEffectRegistry(const Vector3 *positions, size_t count)
    : horizontalSplit_(Color{}, Color{}), solid_(Color{}),
      singleLED_(positions, count, Color{}) {}

ILightEffect *LightEffectRegistry::configure(const LightSettings &settings) {
  const Color color{settings.red, settings.green, settings.blue, 0};
  switch (settings.effect) {
  case LightEffectType::HorizontalSplit:
    horizontalSplit_.setTopColor(color);
    return &horizontalSplit_;
  case LightEffectType::Solid:
    solid_.setColor(color);
    return &solid_;
  case LightEffectType::LavaGlow:
    return &lavaGlow_;
  case LightEffectType::SingleLED:
    singleLED_.setColor(color);
    return &singleLED_;
  }
  return nullptr;
}

void LightEffectRegistry::updateStatus(bool charging, uint32_t now) {
  chargingFlow_.setFrameTime(now);
  chargingFlow_.setCharging(charging);
  lavaGlow_.setFrameTime(now);
}
