#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "interfaces/IMotion.h"
#include "light/LEDPositions.h"
#include "light/Light.h"
#include "light/effects/StartupBatteryEffect.h"
#include "motion/Motion.h"

namespace {
struct EffectEntry {
  const char *name;
  LightEffectType type;
};

const EffectEntry effects[] = {
#include "preview_effects.inc"
};

class PreviewOutput : public ILightOutput {
public:
  void clear() override { pixels.fill(Color{}); }
  void setBrightness(uint8_t value) override { brightness = value; }
  void setPixel(size_t index, const Color &color) override {
    if (index < pixels.size()) pixels[index] = color;
  }
  void show() override {}

  std::array<Color, FUSION_LED_POSITION_COUNT> pixels{};
  uint8_t brightness = 0;
};

class PreviewMotion : public IMotion {
public:
  bool begin() override { return true; }
  bool update() override { return true; }
  bool clearMotionInterrupt() override { return true; }
  const MotionState &state() const override { return motion; }
  MotionState motion{};
};

bool setOrientation(Orientation &orientation, float w, float x, float y, float z) {
  const float norm = std::sqrt(w * w + x * x + y * y + z * z);
  if (!std::isfinite(norm) || norm < 0.00001f) return false;
  w /= norm;
  x /= norm;
  y /= norm;
  z /= norm;
  if (w < 0) {
    w = -w; x = -x; y = -y; z = -z;
  }

  orientation.reset();
  MotionSample sample{};
  sample.acceleration = {0, 0, 1};
  orientation.update(sample);
  const float length = std::sqrt(x * x + y * y + z * z);
  if (length > 0.000001f) {
    constexpr float radiansToDegrees = 57.29577951308232f;
    const float angle = 2.0f * std::atan2(length, w);
    const float scale = angle * radiansToDegrees / (length * 0.2f);
    sample.acceleration = {0, 0, 0};
    sample.gyroscope = {x * scale, y * scale, z * scale};
    sample.timestampMs = 200;
    orientation.update(sample);
  }
  Quaternion result;
  return orientation.getOrientation(result);
}
} // namespace

int main() {
  std::cout << std::setprecision(9) << "{\"positions\":[";
  for (size_t i = 0; i < FUSION_LED_POSITION_COUNT; ++i) {
    const Vector3 &p = LED_POSITIONS_FUSION[i];
    if (i) std::cout << ',';
    std::cout << '[' << p.x << ',' << p.y << ',' << p.z << ']';
  }
  std::cout << "],\"effects\":[";
  for (size_t i = 0; i < sizeof(effects) / sizeof(effects[0]); ++i) {
    if (i) std::cout << ',';
    std::cout << '"' << effects[i].name << '"';
  }
  std::cout << "],\"startupBatteryDurationMs\":"
            << StartupBatteryEffect::DURATION_MS << "}" << std::endl;

  Orientation orientation;
  Spatial spatial(orientation);
  PreviewMotion motion;
  PreviewOutput output;
  Light light(output, spatial, motion, LED_POSITIONS_FUSION, FUSION_LED_POSITION_COUNT);
  if (!light.begin(true)) {
    std::cerr << "Could not initialize the light pipeline." << std::endl;
    return 1;
  }

  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream input(line);
    size_t effect;
    int red, green, blue, intensity, charging, startup, batteryPercent;
    uint32_t time, batteryElapsed;
    float w, x, y, z;
    if (!(input >> effect >> red >> green >> blue >> intensity >> charging >> time >> w >> x >> y >> z
                >> startup >> batteryPercent >> batteryElapsed) ||
        effect >= sizeof(effects) / sizeof(effects[0]) ||
        red < 0 || red > 255 || green < 0 || green > 255 || blue < 0 || blue > 255 ||
        intensity < 0 || intensity > 255 || (charging != 0 && charging != 1) ||
        (startup != 0 && startup != 1) || batteryPercent < 0 || batteryPercent > 100 ||
        !setOrientation(orientation, w, x, y, z)) {
      std::cout << "{\"error\":\"Invalid preview input\"}" << std::endl;
      continue;
    }

    LightSettings settings;
    settings.effect = effects[effect].type;
    settings.red = static_cast<uint8_t>(red);
    settings.green = static_cast<uint8_t>(green);
    settings.blue = static_cast<uint8_t>(blue);
    settings.intensity = static_cast<uint8_t>(intensity);
    motion.motion.timestampMs = time;
    if (!light.setSettings(settings)) {
      std::cout << "{\"error\":\"Effect is not registered in LightEffectRegistry\"}" << std::endl;
      continue;
    }
    bool updated = false;
    if (startup && batteryElapsed >= StartupBatteryEffect::DURATION_MS) {
      const uint32_t startedAt = time - batteryElapsed;
      if (!light.startStartupBatteryEffect(static_cast<uint8_t>(batteryPercent), startedAt)) {
        std::cout << "{\"error\":\"Could not start startup battery preview\"}" << std::endl;
        continue;
      }
      light.updateStatus(charging != 0, time);
      output.setBrightness(static_cast<uint8_t>(intensity));
      light.clear();
      updated = true;
    } else if (startup) {
      const uint32_t startedAt = time - batteryElapsed;
      if (!light.startStartupBatteryEffect(static_cast<uint8_t>(batteryPercent), startedAt)) {
        std::cout << "{\"error\":\"Could not start startup battery preview\"}" << std::endl;
        continue;
      }
      light.updateStatus(charging != 0, time);
      updated = light.update();
    } else {
      light.updateStatus(charging != 0, time);
      updated = light.update();
    }
    if (!updated) {
      std::cout << "{\"error\":\"Firmware light update failed\"}" << std::endl;
      continue;
    }
    std::cout << "{\"brightness\":" << static_cast<int>(output.brightness) << ",\"pixels\":[";
    for (size_t i = 0; i < output.pixels.size(); ++i) {
      if (i) std::cout << ',';
      const Color &c = output.pixels[i];
      std::cout << '[' << static_cast<int>(c.red) << ',' << static_cast<int>(c.green)
                << ',' << static_cast<int>(c.blue) << ',' << static_cast<int>(c.white) << ']';
    }
    std::cout << "]}" << std::endl;
  }
}
