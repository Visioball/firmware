#pragma once
#include "light/Color.h"

class BatteryColorMapper {
  public:
  static Color Map(const uint8_t percent);
};