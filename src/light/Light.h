#pragma once

#include <array>
#include <stddef.h>

#include "interfaces/ILight.h"
#include "interfaces/IMotion.h"
#include "interfaces/ILightOutput.h"
#include "LED.h"
#include "LightSettings.h"
#include "effects/registry/LightEffectRegistry.h"
#include "motion/spatial/Spatial.h"

class Light : public ILight {
  public:
  static constexpr size_t MAX_LEDS = 72;
  static constexpr uint8_t MAX_BRIGHTNESS = 100;

  private:
  ILightOutput &output_;
  const Spatial &spatial_;
  const IMotion &motion_;
  const Vector3 *positions_;
  const size_t activeLedCount_;
  LightEffectRegistry effects_;
  ILightEffect *selectedEffect_ = nullptr;
  std::array<LED, MAX_LEDS> leds_;
  LightSettings settings_;

  //State flags
  bool initialized_ = false;
  bool connectionAllowsLight_ = true;
  bool charging_ = false;

  bool renderStartupBatteryFrame(const StartupBatteryEffect &effect);

  public:
  Light(ILightOutput &output, const Spatial &spatial, const IMotion &motion,
        const Vector3 *positions, size_t count);
  Light(const Light &) = delete;
  Light &operator=(const Light &) = delete;

  bool begin(bool connectionAllowsLight);
  bool update() override;
  const LightSettings& getSettings() const { return settings_; }
  bool setSettings(const LightSettings &settings);
  void applyConnectionState(bool connectionAllowsLight);
  void updateStatus(bool charging, uint32_t now);
  void clear();

  bool startStartupBatteryEffect(uint8_t percent, uint32_t now);
  bool isStartupEffectActive() const { return effects_.getStartupBatteryEffect().isActive(); }
  bool needsOutputPower() const;
};
