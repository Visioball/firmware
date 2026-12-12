#include <array>
#include <cassert>
#include <vector>

#include "light/Light.h"
#include "light/effects/StartupBatteryEffect.h"
#include "motion/Motion.h"

class BatteryOutput : public ILightOutput {
public:
  void clear() override { pixels.fill(Color{}); }
  void setBrightness(uint8_t value) override { brightness = value; }
  void setPixel(size_t index, const Color &color) override { pixels[index] = color; }
  void show() override {
    frames.push_back(pixels);
    brightnesses.push_back(brightness);
  }

  std::array<Color, 72> pixels{};
  uint8_t brightness = 0;
  std::vector<std::array<Color, 72>> frames;
  std::vector<uint8_t> brightnesses;
};

class StationaryMotion : public IMotion {
public:
  bool begin() override { return true; }
  bool update() override { return true; }
  bool clearMotionInterrupt() override { return true; }
  const MotionState &state() const override { return motion; }
  MotionState motion{};
};

int main() {
  Orientation orientation;
  Spatial spatial(orientation);
  StationaryMotion motion;
  BatteryOutput output;
  std::array<Vector3, 72> positions{};
  Light light(output, spatial, motion, positions.data(), positions.size());
  assert(light.begin(false));
  LightSettings settings = light.getSettings();
  settings.intensity = 0;
  assert(light.setSettings(settings));
  assert(!light.needsOutputPower());
  assert(light.startStartupBatteryEffect(75, 1000));
  assert(light.needsOutputPower());
  for (uint32_t elapsed = 0; elapsed < StartupBatteryEffect::DURATION_MS; elapsed += 10) {
    light.updateStatus(false, 1000 + elapsed);
    assert(light.isStartupEffectActive());
    assert(light.update());
  }
  const auto scheduledFrames = output.frames;
  const auto scheduledBrightnesses = output.brightnesses;
  output.frames.clear();
  output.brightnesses.clear();
  assert(light.startStartupBatteryEffect(75, 0));
  for (uint32_t elapsed = 0; elapsed < StartupBatteryEffect::DURATION_MS; elapsed += 10) {
    light.updateStatus(false, elapsed);
    assert(light.isStartupEffectActive());
    assert(light.update());
  }
  assert(output.frames.size() == 500);
  for (size_t frame = 0; frame < output.frames.size(); ++frame) {
    assert(output.brightnesses[frame] == Light::MAX_BRIGHTNESS);
    assert(output.brightnesses[frame] == scheduledBrightnesses[frame]);
    for (size_t i = 0; i < positions.size(); ++i) {
      const Color &actual = output.frames[frame][i];
      const Color &expected = scheduledFrames[frame][i];
      assert(actual.red == expected.red && actual.green == expected.green &&
             actual.blue == expected.blue && actual.white == expected.white);
    }
  }
  assert(scheduledFrames[0][71].red == 0 && scheduledFrames[0][71].green == 0);
  assert(scheduledFrames[25][0].red == 64 && scheduledFrames[25][0].green == 128);
  assert(scheduledFrames[50][0].red == 128 && scheduledFrames[50][0].green == 255);
  light.updateStatus(false, StartupBatteryEffect::DURATION_MS);
  assert(!light.isStartupEffectActive());
  assert(light.update());
  for (const Color &pixel : output.frames.back()) {
    assert(pixel.red == 0 && pixel.green == 0 && pixel.blue == 0 && pixel.white == 0);
  }
}
