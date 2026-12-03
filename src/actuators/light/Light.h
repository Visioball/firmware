#pragma once

#include <array>
#include <stddef.h>
#include <stdint.h>

#include "interfaces/ILight.h"
#include "interfaces/ILightEffect.h"
#include "interfaces/ILightOutput.h"
#include "LED.h"
#include "motion/spatial/Spatial.h"

class Light : public ILight {

  public:
  static constexpr size_t MAX_LEDS = 72;

  private:
  ILightOutput &output_;
  const Spatial &spatial_;
  ILightEffect *activeEffect_ = nullptr;
  std::array<LED, MAX_LEDS> leds_;
  size_t activeLedCount_;
  bool enabled_ = false;
  uint8_t level_ = 0;

public:
  Light(ILightOutput &output, const Spatial &spatial, size_t activeLedCount);
  void setEffect(ILightEffect &effect);
  bool setPosition(size_t index, const Vector3 &position);
  bool update() override;
  void setEnabled(bool enabled) { enabled_ = enabled; }
  bool isEnabled() const { return enabled_; }
  void setLevel(uint8_t level) { level_ = level; }
  uint8_t getLevel() const { return level_; }
};
