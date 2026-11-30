#include "ChargingFlow.h"

#include <math.h>

#include "actuators/light/LED.h"

namespace {
constexpr uint32_t NFC_BREATH_PERIOD_MS = 1600;
constexpr uint32_t CHARGE_TRAVEL_DURATION_MS = 1000;
constexpr float TWO_PI = 6.28318530718f;
constexpr float CHARGE_GLOW_RADIUS = 1.35f;
constexpr uint8_t FLOW_PATHS[][3] = {
    {2, 1, 0},
    {6, 7, 8},
    {18, 19, 20},
    {23, 22, 21},
};

uint8_t chargingBrightness(size_t ledId, float position) {
  for (const auto &path : FLOW_PATHS) {
    for (uint8_t i = 0; i < 3; ++i) {
      if (ledId != path[i]) continue;
      const float distance = fabsf(position - i);
      const float proximity = 1.0f - distance / CHARGE_GLOW_RADIUS;
      if (proximity <= 0.0f) return 0;
      const float eased = proximity * proximity * (3.0f - 2.0f * proximity);
      return static_cast<uint8_t>(255.0f * eased + 0.5f);
    }
  }
  return 0;
}

uint8_t addSaturated(uint8_t first, uint8_t second) {
  const uint16_t sum = static_cast<uint16_t>(first) + second;
  return static_cast<uint8_t>(sum > 255 ? 255 : sum);
}
}

Color ChargingFlow::startupBatteryColor(size_t ledId, uint8_t percent, uint32_t elapsedMs) {
  if (elapsedMs >= STARTUP_BATTERY_DURATION_MS) return {};
  for (const auto &path : FLOW_PATHS) {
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
  const float phase = static_cast<float>(timeMs % NFC_BREATH_PERIOD_MS) /
                      NFC_BREATH_PERIOD_MS;
  const float envelope = 0.5f - 0.5f * cosf(TWO_PI * phase);
  nfcBlue_ = static_cast<uint8_t>(100.0f + 100.0f * envelope + 0.5f);
}

bool ChargingFlow::update(LED &led, const Spatial &) const {
  Color color{};
  if (nfcIndicatorEnabled_ && led.id >= 63 && led.id < 72) {
    color = {0, static_cast<uint8_t>(nfcBlue_ * 2 / 3), nfcBlue_, 0};
  }

  if (charging_) {
    const uint32_t cycle = frameTimeMs_ % (2 * CHARGE_TRAVEL_DURATION_MS);
    const float progress = cycle <= CHARGE_TRAVEL_DURATION_MS
        ? static_cast<float>(cycle) / CHARGE_TRAVEL_DURATION_MS
        : static_cast<float>(2 * CHARGE_TRAVEL_DURATION_MS - cycle) /
              CHARGE_TRAVEL_DURATION_MS;
    const float easedProgress = progress * progress * (3.0f - 2.0f * progress);
    const float position = easedProgress * 2.0f;
    color.green = addSaturated(color.green, chargingBrightness(led.id, position));
  }

  led.color = color;
  return true;
}
