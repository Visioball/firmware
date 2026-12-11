#include <array>
#include <cassert>
#include <vector>

#include "Arduino.h"
#include "light/Light.h"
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
  assert(light.begin(true));
  testTimeMs = 0;
  assert(light.showStartupBatteryLevel(75));
  assert(testTimeMs == ChargingFlow::STARTUP_BATTERY_DURATION_MS);
  assert(output.frames.size() == 51);
  const auto hardwareFrames = output.frames;
  const auto hardwareBrightnesses = output.brightnesses;
  output.frames.clear();
  output.brightnesses.clear();
  for (uint32_t elapsed = 0; elapsed < ChargingFlow::STARTUP_BATTERY_DURATION_MS; elapsed += 10) {
    assert(light.showStartupBatteryFrame(75, elapsed));
  }
  assert(output.frames.size() == 50);
  for (size_t frame = 0; frame < output.frames.size(); ++frame) {
    assert(output.brightnesses[frame] == hardwareBrightnesses[frame]);
    for (size_t i = 0; i < positions.size(); ++i) {
      const Color &actual = output.frames[frame][i];
      const Color &expected = hardwareFrames[frame][i];
      assert(actual.red == expected.red && actual.green == expected.green &&
             actual.blue == expected.blue && actual.white == expected.white);
    }
  }
  assert(hardwareFrames[25][0].red == 128 && hardwareFrames[25][0].green == 255);
  for (const Color &pixel : hardwareFrames.back()) {
    assert(pixel.red == 0 && pixel.green == 0 && pixel.blue == 0 && pixel.white == 0);
  }
}
