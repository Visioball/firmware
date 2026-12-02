#pragma once

#include <array>
#include <stddef.h>

#include "interfaces/ILight.h"
#include "interfaces/IMotion.h"
#include "interfaces/ILightEffect.h"
#include "interfaces/ILightOutput.h"
#include "LED.h"
#include "LightSettings.h"
#include "effects/ChargingFlow.h"
#include "effects/HorizontalSplit.h"
#include "motion/spatial/Spatial.h"

class Light : public ILight {

  public:
  static constexpr size_t MAX_LEDS = 72;
  static constexpr uint8_t MAX_BRIGHTNESS = 100;

  private:
  ILightOutput &output_;
  const Spatial &spatial_;
  const IMotion &motion_;
  ILightEffect *activeEffect_ = nullptr;
  std::array<LED, MAX_LEDS> leds_;
  size_t activeLedCount_;
  LightSettings settings_;
  HorizontalSplit horizontalSplit_{{255, 0, 0, 0}, {}};
  ChargingFlow chargingFlow_;
  bool connectionAllowsLight_ = true;
  bool enabled_ = false;
  uint8_t level_ = 0;

public:
  Light(ILightOutput &output, const Spatial &spatial, const IMotion &motion, size_t activeLedCount);
  bool begin(const Vector3 *positions, bool connectionAllowsLight);
  const LightSettings &settings() const { return settings_; }
  void setSettings(const LightSettings &settings);
  void applySettings(bool connectionAllowsLight);
  void updateStatus(bool charging, bool connected, uint32_t now);
  void renderStartupBatteryLevel(uint8_t percent, uint32_t elapsedMs);
#ifdef ARDUINO
  void showStartupBatteryLevel(uint8_t percent);
#endif
  void clear();
  void setEnabled(bool enabled) { enabled_ = enabled; }
  bool isEnabled() const { return enabled_; }
  void setLevel(uint8_t level) { level_ = level; }
  void setEffect(ILightEffect &effect);
  bool setPosition(size_t index, const Vector3 &position);
  bool update() override;
};
