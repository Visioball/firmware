#include "ChargingFlow.h"

#include <math.h>

#include "actuators/light/LED.h"

namespace {
constexpr uint32_t CHARGE_CYCLE_MS = 1500;
constexpr uint32_t BLE_CYCLE_MS = 2000;
constexpr float TWO_PI = 6.28318530718f;
constexpr float GLOW_RADIUS = 1.35f;
constexpr uint8_t CHARGE_PATHS[][3] = {
    {2, 1, 0},
    {6, 7, 8},
    {18, 19, 20},
    {23, 22, 21},
};
constexpr uint8_t BLE_PATHS[][3] = {
    {12, 13, 14},
    {17, 16, 15},
    {39, 40, 41},
    {44, 43, 42},
};

template <size_t N>
uint8_t flowBrightness(size_t ledId, float position, const uint8_t (&paths)[N][3],
                       bool circular) {
  for (const auto &path : paths) {
    for (uint8_t i = 0; i < 3; ++i) {
      if (ledId != path[i]) continue;
      float distance = fabsf(position - i);
      if (circular && distance > 1.5f) distance = 3.0f - distance;
      const float proximity = 1.0f - distance / GLOW_RADIUS;
      if (proximity <= 0.0f) return 0;
      const float eased = proximity * proximity * (3.0f - 2.0f * proximity);
      return static_cast<uint8_t>(255.0f * eased + 0.5f);
    }
  }
  return 0;
}
}

Color ChargingFlow::startupBatteryColor(size_t ledId, uint8_t percent, uint32_t elapsedMs) {
  if (elapsedMs >= STARTUP_BATTERY_DURATION_MS) return {};
  for (const auto &path : CHARGE_PATHS) {
    for (uint8_t pathLed : path) {
      if (ledId != pathLed) continue;
      const float phase = static_cast<float>(elapsedMs) / STARTUP_BATTERY_DURATION_MS;
      const float wave = sinf(TWO_PI * 0.5f * phase);
      const float brightness = wave * wave;
      const float red = percent <= 50 ? 255.0f : (100 - percent) * 255.0f / 50.0f;
      const float green = percent >= 50 ? 255.0f : percent * 255.0f / 50.0f;
      return {static_cast<uint8_t>(red * brightness + 0.5f),
              static_cast<uint8_t>(green * brightness + 0.5f), 0, 0};
    }
  }
  return {};
}

void ChargingFlow::setFrameTime(uint32_t timeMs) {
  frameTimeMs_ = timeMs;
}

bool ChargingFlow::update(LED &led, const Spatial &, const MotionState &) const {
  Color color{};
  if (nfcIndicatorEnabled_) {
    const float phase = static_cast<float>(frameTimeMs_ % BLE_CYCLE_MS) / BLE_CYCLE_MS;
    const float position = -GLOW_RADIUS + phase * (2.0f + 2.0f * GLOW_RADIUS);
    color.blue = flowBrightness(led.id, position, BLE_PATHS, false);
  }

  if (charging_) {
    const float position = static_cast<float>(frameTimeMs_ % CHARGE_CYCLE_MS) *
                           3.0f / CHARGE_CYCLE_MS;
    color.green = flowBrightness(led.id, position, CHARGE_PATHS, true);
  }

  led.color = color;
  return true;
}
