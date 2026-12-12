#pragma once

#include <stdint.h>

#include "light/Color.h"

class StartupBatteryEffect {
  private:
  bool active_ = false;
  bool critical_ = false;
  uint32_t startedAt_ = 0;
  Color baseColor_{};
  Color color_{};

  public:
  static constexpr uint32_t DURATION_MS = 5000;

  bool start(uint8_t percent, uint32_t now);
  void setFrameTime(uint32_t now);
  bool isActive() const { return active_; }
  Color currentColor() const { return color_; }
};
