#include "Light.h"
#include "motion/Motion.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

Light::Light(ILightOutput &output, const Spatial &spatial, const IMotion &motion,
             const Vector3 *positions, size_t count)
    : output_(output), spatial_(spatial), motion_(motion), positions_(positions),
      activeLedCount_(count) {}

bool Light::begin(bool connectionAllowsLight) {
  if (positions_ == nullptr || activeLedCount_ > leds_.size()) return false;
  for (size_t i = 0; i < activeLedCount_; ++i) {
    leds_[i].id = i;
    leds_[i].position = positions_[i];
    leds_[i].hasPosition = true;
  }
  applyConnectionState(connectionAllowsLight);
  if (!setSettings(settings_)) return false;
  initialized_ = true;
  return true;
}

bool Light::setSettings(const LightSettings &settings) {
  ILightEffect *effect = effects_.selectEffect(settings); //transfers the enum in settings to the actual effect ptr
  if (effect == nullptr) return false;
  settings_ = settings;
  selectedEffect_ = effect;
  return true;
}

void Light::applyConnectionState(bool connectionAllowsLight) {
  connectionAllowsLight_ = connectionAllowsLight;
}

void Light::updateStatus(bool charging, uint32_t now) {
  charging_ = charging;
  effects_.updateStatus(charging, now);
}

void Light::clear() {
  output_.clear();
  output_.show();
}

bool Light::update() {
  if (!charging_ && (!settings_.enabled || !connectionAllowsLight_)) {
    clear();
    return true;
  } // Check for connection, charging and 
  if (!initialized_) return false;
  ILightEffect *effect = charging_ ? &effects_.getChargingEffect() : selectedEffect_;
  if (!effect) return false;
  const MotionState motion = motion_.state();
  for (size_t i = 0; i < activeLedCount_; ++i) {
    if (!(*effect).update(leds_[i], spatial_, motion)) return false;
  }
  const uint8_t brightness = static_cast<uint8_t>(
      (static_cast<uint16_t>(settings_.intensity) * MAX_BRIGHTNESS + 127) / 255);
  output_.setBrightness(brightness);
  output_.clear();
  for (size_t i = 0; i < activeLedCount_; ++i) {
    output_.setPixel(i, leds_[i].color);
  }
  output_.show();
  return true;
}

bool Light::showStartupBatteryFrame(uint8_t percent, uint32_t elapsedMs) {
  if (activeLedCount_ > leds_.size()) return false;
  output_.setBrightness(settings_.intensity);
  output_.clear();
  for (size_t i = 0; i < activeLedCount_; ++i) {
    output_.setPixel(i, ChargingFlow::startupBatteryColor(i, percent, elapsedMs));
  }
  output_.show();
  return true;
}

#ifdef ARDUINO
bool Light::showStartupBatteryLevel(uint8_t percent) {
  if (activeLedCount_ > leds_.size()) return false;
  const uint32_t startedAt = millis();
  uint32_t elapsed = 0;
  while (elapsed < ChargingFlow::STARTUP_BATTERY_DURATION_MS) {
    if (!showStartupBatteryFrame(percent, elapsed)) return false;
    delay(10);
    elapsed = millis() - startedAt;
  }
  clear();
  return true;
}
#endif
