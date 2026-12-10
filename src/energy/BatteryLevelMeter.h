#pragma once

#include <stddef.h>
#include <stdint.h>

class BatteryLevelMeter {
public:
  virtual ~BatteryLevelMeter() = default;
  virtual bool readLevel(uint8_t &percent) = 0;
  virtual bool readVoltage(uint16_t &millivolts) {
    (void)millivolts;
    return false;
  }

  static uint8_t estimateSingleCellPercent(uint32_t millivolts) {
    struct VoltagePoint {
      uint16_t millivolts;
      uint8_t percent;
    };
    static constexpr VoltagePoint CURVE[] = {
        {3000, 0}, {3300, 5}, {3500, 10}, {3600, 20}, {3700, 30}, {3750, 40},
        {3800, 50}, {3850, 60}, {3900, 70}, {4000, 80}, {4100, 90}, {4200, 100}};
    constexpr size_t POINT_COUNT = sizeof(CURVE) / sizeof(CURVE[0]);

    if (millivolts <= CURVE[0].millivolts) return CURVE[0].percent;
    if (millivolts >= CURVE[POINT_COUNT - 1].millivolts) {
      return CURVE[POINT_COUNT - 1].percent;
    }

    for (size_t index = 1; index < POINT_COUNT; ++index) {
      if (millivolts <= CURVE[index].millivolts) {
        const VoltagePoint& lower = CURVE[index - 1];
        const VoltagePoint& upper = CURVE[index];
        const uint32_t voltageRange = upper.millivolts - lower.millivolts;
        const uint32_t percentRange = upper.percent - lower.percent;
        const uint32_t voltageOffset = millivolts - lower.millivolts;
        return static_cast<uint8_t>(lower.percent +
            (voltageOffset * percentRange + voltageRange / 2) / voltageRange);
      }
    }
    return CURVE[POINT_COUNT - 1].percent;
  }
};
