#include "ChargingFlow.h"

#include "actuators/light/LED.h"

namespace {
constexpr uint32_t STEP_DURATION_MS = 250;
constexpr uint8_t FLOW_PATHS[][3] = {
    {2, 1, 0},
    {6, 7, 8},
    {18, 19, 20},
    {23, 22, 21},
};
constexpr Color CHARGING_COLOR{0, 255, 0, 0};
}

bool ChargingFlow::update(LED &led, const Spatial &) const {
  const uint8_t step = (frameTimeMs_ / STEP_DURATION_MS) % 3;
  for (const auto &path : FLOW_PATHS) {
    if (led.id == path[step]) {
      led.color = CHARGING_COLOR;
      return true;
    }
  }
  led.color = {};
  return true;
}
