#include "Light.h"
#include "motion/Motion.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

Light::Light(ILightOutput &output, const Spatial &spatial, const IMotion &motion, size_t activeLedCount)
    : output_(output), spatial_(spatial), motion_(motion), activeLedCount_(activeLedCount) {
  for (size_t i = 0; i < leds_.size(); ++i) {
    leds_[i].id = i;
  }
}

bool Light::begin(const Vector3 *positions, bool connectionAllowsLight) {
  for (size_t i = 0; i < activeLedCount_; ++i) {
    if (!setPosition(i, positions[i])) return false;
  }
  setEffect(horizontalSplit_);
  applySettings(connectionAllowsLight);
  return true;
}

void Light::setSettings(const LightSettings &settings) {
  settings_ = settings;
  applySettings(connectionAllowsLight_);
}

void Light::applySettings(bool connectionAllowsLight) {
  connectionAllowsLight_ = connectionAllowsLight;
  setEnabled(settings_.enabled && connectionAllowsLight_);
  setLevel(settings_.intensity);
  horizontalSplit_.setTopColor({settings_.red, settings_.green, settings_.blue, 0});
}

void Light::updateStatus(bool charging, bool connected, uint32_t now) {
  chargingFlow_.setFrameTime(now);
  if (charging || !connected) {
    chargingFlow_.setCharging(charging);
    chargingFlow_.setNfcIndicator(!connected);
    setEffect(chargingFlow_);
    setEnabled(true);
    return;
  }
  setEffect(horizontalSplit_);
  setEnabled(settings_.enabled && connectionAllowsLight_);
}

void Light::renderStartupBatteryLevel(uint8_t percent, uint32_t elapsedMs) {
  output_.setBrightness(settings_.intensity);
  output_.clear();
  for (size_t i = 0; i < activeLedCount_; ++i) {
    output_.setPixel(i, ChargingFlow::startupBatteryColor(i, percent, elapsedMs));
  }
  output_.show();
}

#ifdef ARDUINO
void Light::showStartupBatteryLevel(uint8_t percent) {
  const uint32_t startedAt = millis();
  uint32_t elapsed = 0;
  while (elapsed < ChargingFlow::STARTUP_BATTERY_DURATION_MS) {
    renderStartupBatteryLevel(percent, elapsed);
    delay(10);
    elapsed = millis() - startedAt;
  }
  clear();
}
#endif

void Light::clear() {
  output_.clear();
  output_.show();
}

void Light::setEffect(ILightEffect &effect) { activeEffect_ = &effect; }

bool Light::setPosition(size_t index, const Vector3 &position) {
  if (index >= leds_.size()) {
    return false;
  }
  leds_[index].position = position;
  leds_[index].hasPosition = true;
  return true;
}

bool Light::update() {
  if (activeLedCount_ > leds_.size()) {
    return false;
  }
  if (!enabled_) {
    output_.clear();
    output_.show();
    return true;
  }
  if (activeEffect_ == nullptr) {
    return false;
  }
  const MotionState motion = motion_.state();
  for (size_t i = 0; i < activeLedCount_; ++i) {
    if (!activeEffect_->update(leds_[i], spatial_, motion)) {
      return false;
    }
  }
  const uint8_t brightness = static_cast<uint8_t>(
      (static_cast<uint16_t>(level_) * MAX_BRIGHTNESS + 127) / 255);
  output_.setBrightness(brightness);
  output_.clear();
  for (size_t i = 0; i < activeLedCount_; ++i) {
    output_.setPixel(i, leds_[i].color);
  }
  output_.show();
  return true;
}
