#include <array>
#include <cassert>
#include <cmath>
#include <limits>

#include "Adafruit_NeoPixel.h"
#include "Ball.h"
#include "light/Light.h"
#include "light/LED.h"
#include "light/LEDOutput.h"
#include "light/LEDPositions.h"
#include "light/effects/LavaGlow.h"
#include "light/effects/HorizontalSplit.h"
#include "light/effects/Solid.h"
#include "light/effects/StartupBatteryEffect.h"
#include "sound/StatusSounds.h"
#include "sound/soundfont/SoundFontMotion.h"
#include "energy/Energy.h"
#include "connections/CommunicationProtocol.h"
#include "interfaces/ISound.h"
#include "interfaces/IMotionSensor.h"
#include "motion/Motion.h"

class FakeLightOutput : public ILightOutput {
public:
  void clear() override {
    for (Color &pixel : pixels) {
      pixel = Color{};
    }
    ++clearCount;
  }
  void setBrightness(uint8_t value) override { brightness = value; }
  void setPixel(size_t index, const Color &color) override {
    assert(index < pixels.size());
    pixels[index] = color;
  }
  void show() override { ++showCount; }

  std::array<Color, 72> pixels;
  uint8_t brightness = 0;
  int clearCount = 0;
  int showCount = 0;
};

class FakeSound : public ISound {
public:
  bool update() override {
    ++updateCount;
    if (observedOutput) showCountAtUpdate = observedOutput->showCount;
    return succeeds;
  }
  int updateCount = 0;
  FakeLightOutput *observedOutput = nullptr;
  int showCountAtUpdate = -1;
  bool succeeds = true;
};

class FakeMotion : public IMotion {
public:
  bool begin() override {
    ++beginCount;
    return beginSucceeds;
  }
  bool update() override {
    ++updateCount;
    return updateSucceeds && succeeds;
  }
  const MotionState &state() const override { return motionState; }
  bool clearMotionInterrupt() override { return true; }
  MotionState motionState;
  int beginCount = 0;
  int updateCount = 0;
  bool beginSucceeds = true;
  bool updateSucceeds = true;
  bool succeeds = true;
};

class FakeLight : public ILight {
public:
  bool update() override { ++updateCount; return succeeds; }
  bool succeeds = true;
  int updateCount = 0;
};

void testBallInterfaces() {
  FakeMotion motion;
  FakeLight light;
  FakeSound sound;
  Ball ball(motion, light, sound);
  motion.beginSucceeds = false;
  assert(!ball.begin() && motion.beginCount == 1);
  motion.beginSucceeds = true;
  assert(ball.begin() && motion.beginCount == 2);
  assert(ball.update());
  assert(motion.updateCount == 1 && light.updateCount == 1 && sound.updateCount == 1);
  sound.succeeds = false;
  assert(!ball.update());
  assert(light.updateCount == 2 && sound.updateCount == 2);
  motion.succeeds = false;
  assert(!ball.update());
  assert(light.updateCount == 2 && sound.updateCount == 2);

}

class FakeMotionSensor : public IMotionSensor {
public:
  FakeMotionSensor() {
    nextSample.acceleration.x = 0.1f;
    nextSample.acceleration.y = 0.2f;
    nextSample.acceleration.z = 0.9f;
    nextSample.gyroscope.x = 1.0f;
    nextSample.gyroscope.y = 2.0f;
    nextSample.gyroscope.z = 3.0f;
  }
  bool begin() override { return true; }
  bool read(MotionSample &sample) override {
    if (!readSucceeds) {
      return false;
    }
    sample = nextSample;
    nextSample.timestampMs += 10;
    return true;
  }
  bool clearMotionInterrupt() override {
    ++clearCount;
    return clearSucceeds;
  }
  bool readSucceeds = true;
  bool clearSucceeds = true;
  int clearCount = 0;
  MotionSample nextSample;
};

class FakeBatteryLevelMeter : public BatteryLevelMeter {
public:
  bool readLevel(uint8_t &percent) override {
    ++readCount;
    percent = level;
    return succeeds;
  }
  bool readVoltage(uint16_t &millivolts) override {
    ++voltageReadCount;
    millivolts = voltage;
    return voltageSucceeds;
  }
  uint8_t level = 0;
  bool succeeds = true;
  int readCount = 0;
  uint16_t voltage = 0;
  bool voltageSucceeds = true;
  int voltageReadCount = 0;
};

class FakeMotionInterrupt : public FakeMotion {
public:
  bool clearMotionInterrupt() override {
    ++clearCount;
    return succeeds;
  }
  bool succeeds = true;
  int clearCount = 0;
};

void testLEDOutput() {
  Adafruit_NeoPixel first(72);
  Adafruit_NeoPixel second(36);
  LEDOutput output(first, second, 36);

  first.pixels[0] = 1;
  second.pixels[0] = 1;
  output.begin();
  assert(first.beginCount == 1 && second.beginCount == 1);
  assert(first.showCount == 1 && second.showCount == 1);
  assert(first.pixels[0] == 0 && second.pixels[0] == 0);
  first.showCount = second.showCount = 0;

  for (size_t i = 0; i < 72; ++i) {
    const Color color{static_cast<uint8_t>(i + 1), 2, 3, 4};
    output.setPixel(i, color);
    const uint32_t expected = first.Color(color.red, color.green, color.blue, color.white);
    assert(first.pixels[i] == expected);
    if (i < 36) {
      assert(second.pixels[i] == 0);
    } else {
      assert(second.pixels[i - 36] == expected);
    }
  }
  output.setBrightness(42);
  output.show();
  assert(first.brightness == 42 && second.brightness == 42);
  assert(first.showCount == 1 && second.showCount == 1);
  output.clear();
  for (uint32_t pixel : first.pixels) assert(pixel == 0);
  for (uint32_t pixel : second.pixels) assert(pixel == 0);

  Adafruit_NeoPixel single(72);
  LEDOutput singleOutput(single);
  singleOutput.begin();
  assert(single.beginCount == 1 && single.showCount == 1);
  single.showCount = 0;
  singleOutput.setPixel(71, {1, 2, 3, 4});
  assert(single.pixels[71] == single.Color(1, 2, 3, 4));
  singleOutput.show();
  assert(single.showCount == 1 && second.showCount == 1);
}

void testRollingSpeed() {
  FakeMotionSensor sensor;
  sensor.nextSample.acceleration = {0, 0, 1};
  sensor.nextSample.gyroscope = {180, 0, 0};
  Orientation orientation;
  Motion motion(sensor, orientation);
  float speed = -1;
  float direction = 2;
  assert(!motion.getRollingSpeed(speed) && speed == -1);
  assert(!motion.getRollingDirection(direction) && direction == 2);
  assert(motion.begin());
  assert(motion.update());
  assert(motion.getRollingSpeed(speed) && std::fabs(speed - 3.14159265f) < 0.001f);
  assert(motion.getRollingDirection(direction) && std::fabs(direction + 1.0f) < 0.001f);

  sensor.nextSample.gyroscope = {-180, 0, 0};
  sensor.nextSample.timestampMs = 0;
  assert(motion.update());
  assert(motion.getRollingSpeed(speed) && std::fabs(speed - 3.14159265f) < 0.001f);
  assert(motion.getRollingDirection(direction) && std::fabs(direction) < 0.001f);

  sensor.nextSample.gyroscope = {0, 0, 180};
  sensor.nextSample.timestampMs = 0;
  for (int i = 0; i < 30; ++i) {
    sensor.nextSample.timestampMs = 0;
    assert(motion.update());
  }
  assert(motion.getRollingSpeed(speed) && speed < 0.001f);
  assert(!motion.getRollingDirection(direction));

  sensor.readSucceeds = false;
  assert(!motion.update());
  speed = -1;
  assert(!motion.getRollingSpeed(speed) && speed == -1);
  assert(!motion.getRollingDirection(direction));

  sensor.readSucceeds = true;
  sensor.nextSample.acceleration = {1, 0, 0};
  sensor.nextSample.gyroscope = {180, 0, 0};
  assert(motion.update());
  assert(motion.getRollingSpeed(speed) && speed < 0.001f);
  sensor.nextSample.timestampMs = 0;
  sensor.nextSample.gyroscope = {0, 180, 0};
  assert(motion.update());
  assert(motion.getRollingSpeed(speed) && std::fabs(speed - 0.5f * 3.14159265f) < 0.001f);
  sensor.nextSample.timestampMs = 0;
  assert(motion.update());
  assert(motion.getRollingSpeed(speed) && std::fabs(speed - 0.75f * 3.14159265f) < 0.001f);
}

void testLinearAcceleration() {
  FakeMotionSensor sensor;
  sensor.nextSample.acceleration = {0, 0, 1};
  sensor.nextSample.gyroscope = {0, 0, 0};
  Orientation orientation;
  Motion motion(sensor, orientation);
  float acceleration = -1.0f;
  assert(!motion.getLinearAcceleration(acceleration));
  assert(motion.begin() && motion.update());
  assert(motion.getLinearAcceleration(acceleration) && acceleration < 0.001f);

  sensor.nextSample.timestampMs = 0;
  sensor.nextSample.acceleration = {0.15f, 0, 1};
  assert(motion.update());
  assert(motion.getLinearAcceleration(acceleration) &&
         std::fabs(acceleration - 0.15f) < 0.001f);
  SoundFontMotion audio;
  audio.setMotion(motion.state());
  assert(audio.intervalSeconds() < 0.32f);
  assert(audio.advance(1.0f / (audio.intervalSeconds() * 1000.0f)));
  sensor.nextSample.acceleration = {0, 0, std::numeric_limits<float>::quiet_NaN()};
  assert(motion.update());
  assert(!motion.getLinearAcceleration(acceleration));
  sensor.readSucceeds = false;
  assert(!motion.update());
  assert(!motion.getLinearAcceleration(acceleration));

  sensor.readSucceeds = true;
  sensor.nextSample.acceleration = {1, 0, 0};
  assert(motion.update());
  assert(motion.getLinearAcceleration(acceleration) && acceleration < 0.001f);
}

void testSoundFontMotion() {
  FakeMotionSensor sensor;
  sensor.nextSample.acceleration = {0, 0, 1};
  sensor.nextSample.gyroscope = {0, 0, 0};
  Orientation orientation;
  Motion motion(sensor, orientation);
  assert(motion.begin() && motion.update());
  SoundFontMotion idle;
  idle.setMotion(motion.state());
  assert(std::fabs(idle.intervalSeconds() - 1.6f) < 0.001f);
  assert(idle.note(0) == 48 && idle.note(4) == 57);
  for (int percent : {80, 120}) {
    idle.setNextInterval(percent);
    int elapsed = 1;
    while (!idle.advance(1.0f / (idle.intervalSeconds() * 1000.0f))) {
      assert(++elapsed <= percent * 16 + 2);
    }
    assert(elapsed >= percent * 16 - 2);
  }

  float previousInterval = 1.7f;
  int previousStrikes = 0;
  for (float speed : {0.0f, 3.0f, 6.0f, 12.0f, 24.0f}) {
    assert(motion.begin());
    sensor.nextSample.timestampMs = 0;
    sensor.nextSample.gyroscope = {0, speed * 57.2957795f, 0};
    assert(motion.update());
    SoundFontMotion rate;
    rate.setMotion(motion.state());
    assert(rate.intervalSeconds() < previousInterval);
    previousInterval = rate.intervalSeconds();
    int strikes = 0;
    for (int sample = 0; sample < 10000; ++sample) {
      if (rate.advance(1.0f / (rate.intervalSeconds() * 1000.0f))) {
        ++strikes;
        rate.setNextInterval(100);
      }
    }
    const int expected = static_cast<int>(10.0f / rate.intervalSeconds());
    assert(strikes >= expected - 1 && strikes <= expected + 1);
    assert(strikes > previousStrikes);
    previousStrikes = strikes;
  }

  assert(motion.begin());
  sensor.nextSample.timestampMs = 0;
  sensor.nextSample.gyroscope = {0, 57.2957795f, 0};
  assert(motion.update());
  SoundFontMotion notes;
  notes.setMotion(motion.state());
  const int slowNote = notes.note(0);
  assert(motion.begin());
  sensor.nextSample.timestampMs = 0;
  sensor.nextSample.gyroscope = {0, 2.0f * 57.2957795f, 0};
  assert(motion.update());
  notes.setMotion(motion.state());
  assert(notes.note(0) > slowNote);
  assert(motion.begin());
  sensor.nextSample.timestampMs = 0;
  sensor.nextSample.gyroscope = {24.0f * 57.2957795f, 0, 0};
  assert(motion.update());
  notes.setMotion(motion.state());
  const int oppositeNote = notes.note(0);
  assert(motion.begin());
  sensor.nextSample.timestampMs = 0;
  sensor.nextSample.gyroscope.x = -24.0f * 57.2957795f;
  assert(motion.update());
  notes.setMotion(motion.state());
  assert(notes.note(0) > oppositeNote && notes.note(4) == 81);

  assert(motion.begin());
  sensor.nextSample.gyroscope = {0, 0, 0};
  sensor.nextSample.timestampMs = 0;
  assert(motion.update());
  sensor.nextSample.acceleration = {0.15f, 0, 1};
  sensor.nextSample.timestampMs = 1;
  assert(motion.update());
  assert(motion.state().movementStarted && motion.state().activityLevel > 0.0f);
  SoundFontMotion acceleration;
  acceleration.setMotion(motion.state());
  assert(acceleration.intervalSeconds() < 0.32f);
  assert(acceleration.note(0) == 48 && acceleration.note(4) == 57);
  assert(acceleration.advance(1.0f / (acceleration.intervalSeconds() * 1000.0f)));
  sensor.nextSample.acceleration = {0, 0, 1};
  sensor.nextSample.timestampMs = 151;
  assert(motion.update());
  const float decayingLevel = motion.state().activityLevel;
  assert(decayingLevel > 0.0f && !motion.state().movementStarted);
  sensor.nextSample.timestampMs = 1501;
  assert(motion.update());
  assert(motion.state().activityLevel < decayingLevel);
  sensor.readSucceeds = false;
  assert(!motion.update());
  assert(!motion.state().rollingSpeedValid && motion.state().activityLevel == 0.0f);
}

void testLightStatusLifecycle() {
  FakeMotionSensor sensor;
  sensor.nextSample.acceleration = {0, 0, 1};
  sensor.nextSample.gyroscope = {0, 0, 0};
  Orientation orientation;
  Motion motion(sensor, orientation);
  assert(motion.begin() && motion.update());
  Spatial spatial(orientation);
  FakeLightOutput output;
  std::array<Vector3, 72> positions;
  positions.fill({0, 0, 1});
  Light light(output, spatial, motion, positions.data(), positions.size());
  assert(light.begin(false));
  LightSettings settings;
  settings.enabled = false;
  settings.intensity = 77;
  settings.red = 12;
  settings.green = 34;
  settings.blue = 56;
  assert(light.setSettings(settings));

  light.updateStatus(false, 500);
  assert(light.update());
  assert(output.pixels[0].red == 0 && output.pixels[0].green == 0);
  light.updateStatus(true, 500);
  assert(light.update());
  assert(output.pixels[1].green > 0);
  light.updateStatus(false, 600);
  assert(light.update());
  for (const Color &pixel : output.pixels) {
    assert(pixel.red == 0 && pixel.green == 0 && pixel.blue == 0);
  }
  assert(!light.getSettings().enabled && light.getSettings().intensity == 77);

  settings.enabled = true;
  assert(light.setSettings(settings));
  light.applyConnectionState(true);
  light.updateStatus(true, 700);
  assert(light.update());
  assert(output.pixels[1].green > 0);
  light.updateStatus(false, 800);
  assert(light.update());
  assert(output.pixels[0].red == 12 && output.pixels[0].green == 34 &&
         output.pixels[0].blue == 56);
  light.applyConnectionState(false);
  light.updateStatus(false, 900);
  assert(light.update());
  assert(output.pixels[0].red == 0 && output.pixels[0].green == 0);
  light.clear();
  for (const Color &pixel : output.pixels) {
    assert(pixel.red == 0 && pixel.green == 0 && pixel.blue == 0);
  }

  constexpr size_t CHARGE_PATHS[][3] = {
      {2, 1, 0}, {6, 7, 8}, {18, 19, 20}, {23, 22, 21},
  };
  for (size_t step = 0; step < 4; ++step) {
    light.updateStatus(true, static_cast<uint32_t>(step * 500));
    assert(light.update());
    for (const auto &path : CHARGE_PATHS) {
      assert(output.pixels[path[step % 3]].green == 255);
      assert(output.pixels[path[step % 3]].green > output.pixels[path[(step + 1) % 3]].green);
      assert(output.pixels[path[step % 3]].green > output.pixels[path[(step + 2) % 3]].green);
    }
    for (size_t id = 9; id <= 11; ++id) {
      assert(output.pixels[id].red == 0 && output.pixels[id].green == 0 &&
             output.pixels[id].blue == 0 && output.pixels[id].white == 0);
    }
  }
  light.updateStatus(true, 1499);
  assert(light.update());
  const uint8_t beforeWrap = output.pixels[2].green;
  light.updateStatus(true, 1500);
  assert(light.update());
  assert(output.pixels[2].green - beforeWrap <= 1);

  settings = light.getSettings();
  settings.effect = LightEffectType::Solid;
  settings.red = 91;
  settings.green = 19;
  settings.blue = 7;
  assert(light.setSettings(settings));
  light.applyConnectionState(true);
  assert(light.update());
  assert(output.pixels[1].green > 0 && output.pixels[1].red == 0);
  light.updateStatus(false, 1600);
  assert(light.update());
  assert(output.pixels[0].red == 91 && output.pixels[0].green == 19 &&
         output.pixels[0].blue == 7);
  assert(light.getSettings().effect == LightEffectType::Solid);

  settings.effect = static_cast<LightEffectType>(255);
  assert(!light.setSettings(settings));
  assert(light.getSettings().effect == LightEffectType::Solid);
  assert(light.update() && output.pixels[0].red == 91);
  settings.effect = static_cast<LightEffectType>(3);
  assert(!light.setSettings(settings));
  assert(light.getSettings().effect == LightEffectType::Solid);
  assert(light.update() && output.pixels[0].red == 91);
  settings.effect = LightEffectType::LavaGlow;
  assert(light.setSettings(settings));
  light.updateStatus(false, 2000);
  assert(light.update());
  assert(output.pixels[0].red > 0);
}

void testStartupBatteryIndicator() {
  FakeMotion motion;
  Orientation orientation;
  Spatial spatial(orientation);
  const auto batteryColor = [](uint8_t percent, uint32_t elapsed) {
    StartupBatteryEffect startup;
    assert(startup.start(percent, 0));
    startup.setFrameTime(elapsed);
    return startup.currentColor();
  };
  struct BatteryCase { uint8_t percent; Color color; };
  const BatteryCase cases[] = {
      {0, {255, 0, 0, 0}}, {10, {255, 0, 0, 0}},
      {11, {255, 96, 0, 0}}, {25, {255, 96, 0, 0}},
      {26, {255, 255, 0, 0}}, {50, {255, 255, 0, 0}},
      {51, {128, 255, 0, 0}}, {75, {128, 255, 0, 0}},
      {76, {0, 255, 0, 0}}, {100, {0, 255, 0, 0}},
  };
  for (const BatteryCase &battery : cases) {
    const bool critical = battery.percent <= 10;
    const Color color = batteryColor(battery.percent, critical ? 0 : 500);
    assert(color.red == battery.color.red && color.green == battery.color.green);
    assert(color.blue == 0 && color.white == 0);
    if (critical) {
      const Color beforeOff = batteryColor(battery.percent, 249);
      assert(beforeOff.red == 255);
      const Color off = batteryColor(battery.percent, 250);
      assert(off.red == 0 && off.green == 0 && off.blue == 0 && off.white == 0);
      assert(batteryColor(battery.percent, 500).red == 255);
    } else {
      const Color start = batteryColor(battery.percent, 0);
      assert(start.red == 0 && start.green == 0);
      const Color rising = batteryColor(battery.percent, 250);
      const Color falling = batteryColor(battery.percent, 750);
      assert(rising.red == (battery.color.red + 1) / 2);
      assert(rising.green == (battery.color.green + 1) / 2);
      assert(rising.red == falling.red && rising.green == falling.green);
      const Color next = batteryColor(battery.percent, 1000);
      assert(next.red == 0 && next.green == 0);
    }
    const Color end = batteryColor(battery.percent, 5000);
    assert(end.red == 0 && end.green == 0 && end.blue == 0 && end.white == 0);
    int flashes = 0;
    bool previouslyOn = false;
    Color previous{};
    for (uint32_t elapsed = 0; elapsed < 5000; elapsed += 10) {
      const Color frame = batteryColor(battery.percent, elapsed);
      if (!critical) {
        assert(std::abs(static_cast<int>(frame.red) - previous.red) <= 8);
        assert(std::abs(static_cast<int>(frame.green) - previous.green) <= 8);
      }
      const bool on = frame.red != 0 || frame.green != 0 || frame.blue != 0 || frame.white != 0;
      if (on && !previouslyOn) ++flashes;
      previouslyOn = on;
      previous = frame;
    }
    assert(flashes == (critical ? 10 : 5));
  }

  class CountingSound : public ISound {
  public:
    bool update() override { ++updates; return true; }
    int updates = 0;
  } sound;
  FakeLightOutput output;
  std::array<Vector3, 72> positions{};
  Light light(output, spatial, motion, positions.data(), positions.size());
  assert(!light.startStartupBatteryEffect(50, 100));
  assert(light.begin(false));
  LightSettings settings = light.getSettings();
  settings.enabled = false;
  settings.effect = LightEffectType::Solid;
  settings.red = 7; settings.green = 19; settings.blue = 91;
  assert(light.setSettings(settings));
  assert(!light.needsOutputPower());
  assert(!light.startStartupBatteryEffect(101, 100));
  assert(light.startStartupBatteryEffect(50, 100));
  assert(light.needsOutputPower());
  Ball ball(motion, light, sound);
  light.updateStatus(true, 100);
  assert(ball.update() && output.pixels[71].red == 0 && output.pixels[71].green == 0);
  light.updateStatus(true, 600);
  assert(ball.update() && output.pixels[71].red == 255 && output.pixels[71].green == 255);
  assert(motion.updateCount == 2 && sound.updates == 2);
  settings.enabled = true;
  assert(light.setSettings(settings));
  light.applyConnectionState(true);
  light.updateStatus(false, 5099);
  assert(light.isStartupEffectActive() && light.update());
  light.updateStatus(false, 5100);
  assert(!light.isStartupEffectActive() && light.update());
  assert(output.pixels[0].red == 7 && output.pixels[0].green == 19 && output.pixels[0].blue == 91);
  assert(light.startStartupBatteryEffect(10, UINT32_MAX - 1000));
  light.updateStatus(false, 3998);
  assert(light.isStartupEffectActive());
  light.updateStatus(false, 3999);
  assert(!light.isStartupEffectActive());

  assert(light.startStartupBatteryEffect(25, 100));
  light.updateStatus(true, 350);
  assert(light.update() && output.pixels[0].red == 128 && output.pixels[0].green == 48);
  FakeLightOutput previewOutput;
  Light previewLight(previewOutput, spatial, motion, positions.data(), positions.size());
  assert(previewLight.begin(false));
  assert(previewLight.startStartupBatteryEffect(100, 0));
  previewLight.updateStatus(false, 500);
  assert(previewLight.update());
  assert(previewOutput.pixels[0].red == 0 && previewOutput.pixels[0].green == 255);
  assert(light.isStartupEffectActive() && light.update());
  assert(output.pixels[0].red == 128 && output.pixels[0].green == 48);
  assert(!light.startStartupBatteryEffect(101, 351));
  assert(light.isStartupEffectActive() && light.update() && output.pixels[0].green == 48);
  assert(light.startStartupBatteryEffect(100, 400));
  light.updateStatus(true, 900);
  assert(light.update() && output.pixels[0].red == 0 && output.pixels[0].green == 255);
  light.updateStatus(true, 5400);
  assert(!light.isStartupEffectActive() && light.needsOutputPower() && light.update());
  assert(output.pixels[1].green > 0 && output.pixels[71].green == 0);
}

void testStatusSoundEvents() {
  StatusSoundEvents events;
  assert(events.update(false, false, true, 80, 0) == 0);
  assert(events.update(true, true, true, 80, 100) ==
         statusSoundFlag(StatusSound::BluetoothConnected));
  assert(events.update(false, true, true, 80, 200) == 0);
  assert(events.update(true, true, true, 80, 250) == 0);
  assert(events.update(true, true, true, 80, 549) == 0);
  assert(events.update(true, false, true, 80, 550) ==
         (statusSoundFlag(StatusSound::ChargerConnected) |
          statusSoundFlag(StatusSound::BluetoothDisconnected)));
  assert(events.update(true, false, true, 80, 900) == 0);
  assert(events.update(false, false, true, 80, 1000) == 0);
  assert(events.update(false, false, true, 80, 1299) == 0);
  assert(events.update(false, false, true, 80, 1300) ==
         statusSoundFlag(StatusSound::ChargerDisconnected));

  StatusSoundEvents bootOnCharger;
  assert(bootOnCharger.update(true, false, true, 5, 0) == 0);
  assert(bootOnCharger.update(true, false, true, 5, 10000) == 0);
  assert(!bootOnCharger.warningEnabled());

  StatusSoundEvents battery;
  const uint8_t warning = statusSoundFlag(StatusSound::LowBattery);
  assert(battery.update(false, false, false, 0, 0) == 0);
  assert(battery.update(false, false, true, 11, 100) == 0);
  assert(battery.update(false, false, true, 10, 200) == warning);
  assert(battery.update(false, false, true, 10, 10199) == 0);
  assert(battery.update(false, false, true, 10, 10200) == warning);
  assert(battery.update(false, false, true, 15, 20200) == warning);
  assert(battery.update(false, false, true, 16, 30200) == 0);
  assert(!battery.warningEnabled());
  assert(battery.update(false, false, true, 11, 40200) == 0);
  assert(battery.update(false, false, true, 9, 50200) == warning);
  assert(battery.update(true, false, true, 9, 50201) == 0);
  assert(!battery.warningEnabled());
  assert(battery.update(true, false, true, 9, 50501) ==
         statusSoundFlag(StatusSound::ChargerConnected));
  assert(battery.update(false, false, true, 9, 51000) == 0);
  assert(battery.update(false, false, true, 9, 51300) ==
         (statusSoundFlag(StatusSound::ChargerDisconnected) | warning));
  assert(battery.update(false, false, false, 0, 61300) == 0);
  assert(!battery.warningEnabled());

  StatusSoundEvents rollover;
  assert(rollover.update(false, false, true, 5, UINT32_MAX - 1000) == warning);
  assert(rollover.update(false, false, true, 5, 8998) == 0);
  assert(rollover.update(false, false, true, 5, 8999) == warning);
}

void testStatusSoundSequence() {
  StatusSoundSequence sequence;
  assert(sequence.enqueue(StatusSound::Startup));
  assert(sequence.enqueue(StatusSound::BluetoothConnected));
  assert(sequence.busy());
  assert(sequence.update(0).midi == 72);
  assert(sequence.update(89).midi == -1);
  assert(sequence.update(90).release);
  assert(sequence.update(140).midi == 76);
  assert(sequence.update(280).midi == 79);
  assert(sequence.update(420).midi == 84);
  assert(sequence.update(680).release);
  assert(sequence.update(979).midi == -1);
  assert(sequence.busy());
  sequence.update(980);
  assert(sequence.busy());
  assert(sequence.update(981).midi == 74);
  assert(sequence.update(1111).midi == 81);
  sequence.update(1671);
  assert(!sequence.busy());

  assert(sequence.enqueue(StatusSound::LowBattery));
  assert(sequence.update(2000).midi == 67);
  assert(sequence.enqueue(StatusSound::LowBattery));
  assert(sequence.enqueue(StatusSound::ChargerConnected));
  sequence.cancelLowBattery();
  const auto next = sequence.update(2010);
  assert(next.release && next.midi == 72);
  sequence.update(2750);
  assert(!sequence.busy());

  StatusSoundSequence full;
  for (int i = 0; i < 8; ++i) assert(full.enqueue(StatusSound::BluetoothConnected));
  assert(!full.enqueue(StatusSound::ChargerConnected));

  StatusSoundSequence rollover;
  assert(rollover.enqueue(StatusSound::BluetoothDisconnected));
  assert(rollover.update(UINT32_MAX - 99).midi == 81);
  assert(rollover.update(70).midi == 74);
  rollover.update(630);
  assert(!rollover.busy());
}

int main() {
  testBallInterfaces();
  testLightStatusLifecycle();
  testStartupBatteryIndicator();
  testStatusSoundEvents();
  testStatusSoundSequence();
  testLEDOutput();
  testRollingSpeed();
  testLinearAcceleration();
  testSoundFontMotion();
  CommunicationProtocol::DeviceStatus status;
  status.lightEnabled = true;
  status.lightIntensity = 128;
  status.audioPlaying = true;
  status.audioVolume = 42;
  status.charging = true;
  auto packet = CommunicationProtocol::encode(status);
  assert((packet == std::array<uint8_t, 6>{2, 3, 128, 42, 0, 255}));
  status.batteryAvailable = true;
  status.batteryLevel = 75;
  status.chargingAvailable = true;
  packet = CommunicationProtocol::encode(status);
  status.audioModeIndex = 4;
  packet = CommunicationProtocol::encode(status);
  assert((packet == std::array<uint8_t, 6>{2, 31, 128, 42, 75, 4}));
  assert(BatteryLevelMeter::estimateSingleCellPercent(2900) == 0);
  assert(BatteryLevelMeter::estimateSingleCellPercent(3000) == 0);
  assert(BatteryLevelMeter::estimateSingleCellPercent(3750) == 40);
  assert(BatteryLevelMeter::estimateSingleCellPercent(4200) == 100);
  assert(BatteryLevelMeter::estimateSingleCellPercent(4300) == 100);

  Energy withoutBatteryMeter;
  uint8_t unavailableLevel = 42;
  assert(!withoutBatteryMeter.getBatteryLevel(unavailableLevel) && unavailableLevel == 42);
  assert(withoutBatteryMeter.updateBleConnection(true, false, 0));
  assert(!withoutBatteryMeter.updateBleConnection(true, false, 0));
  assert(withoutBatteryMeter.updateBleConnection(false, false, 0));
  assert(!withoutBatteryMeter.shouldSleep(Config::Energy::INACTIVITY_MS));
  withoutBatteryMeter.setPowerSavingEnabled(true, 100);
  assert(!withoutBatteryMeter.shouldSleep(100 + Config::Energy::INACTIVITY_MS - 1));
  assert(withoutBatteryMeter.shouldSleep(100 + Config::Energy::INACTIVITY_MS));
  withoutBatteryMeter.recordActivity(100 + Config::Energy::INACTIVITY_MS);
  assert(!withoutBatteryMeter.shouldSleep(100 + Config::Energy::INACTIVITY_MS));
  withoutBatteryMeter.updateBleConnection(true, false, 100);
  assert(!withoutBatteryMeter.shouldSleep(100 + 2 * Config::Energy::INACTIVITY_MS));
  withoutBatteryMeter.updateBleConnection(false, false, 100);
  withoutBatteryMeter.setPowerSavingEnabled(false, 200);
  assert(!withoutBatteryMeter.shouldSleep(200 + Config::Energy::INACTIVITY_MS));
  withoutBatteryMeter.setPowerSavingEnabled(true, UINT32_MAX - 100);
  assert(!withoutBatteryMeter.shouldSleep(Config::Energy::INACTIVITY_MS - 102));
  assert(withoutBatteryMeter.shouldSleep(Config::Energy::INACTIVITY_MS - 101));

  Energy connectionEnergy;
  connectionEnergy.setPowerSavingEnabled(true, 0);
  assert(connectionEnergy.updateBleConnection(true, false, 100));
  assert(connectionEnergy.updateBleConnection(false, true, 200));
  const uint32_t lostTimeout = Config::Energy::LOST_CONNECTION_INACTIVITY_MS;
  assert(!connectionEnergy.shouldSleep(200 + lostTimeout - 1));
  assert(connectionEnergy.shouldSleep(200 + lostTimeout));
  const uint32_t movedAt = 200 + lostTimeout - 100;
  connectionEnergy.recordActivity(movedAt);
  assert(!connectionEnergy.shouldSleep(movedAt + lostTimeout - 1));
  assert(connectionEnergy.shouldSleep(movedAt + lostTimeout));
  assert(connectionEnergy.updateBleConnection(true, false, movedAt + lostTimeout));
  assert(!connectionEnergy.shouldSleep(movedAt + 2 * lostTimeout));
  assert(connectionEnergy.updateBleConnection(false, false, movedAt + lostTimeout + 100));
  assert(connectionEnergy.shouldSleep(movedAt + lostTimeout + Config::Energy::INACTIVITY_MS));

  Energy rolloverEnergy;
  rolloverEnergy.setPowerSavingEnabled(true, UINT32_MAX - 100);
  rolloverEnergy.updateBleConnection(true, false, UINT32_MAX - 100);
  rolloverEnergy.updateBleConnection(false, true, UINT32_MAX - 100);
  assert(!rolloverEnergy.shouldSleep(Config::Energy::LOST_CONNECTION_INACTIVITY_MS - 102));
  assert(rolloverEnergy.shouldSleep(Config::Energy::LOST_CONNECTION_INACTIVITY_MS - 101));

  FakeMotionInterrupt interrupt;
  Energy motionEnergy;
  motionEnergy.beginMotionMonitoring(0, 0);
  const uint32_t idleTimeout = Config::Energy::INACTIVITY_MS;
  const uint32_t retryTimeout = Config::Energy::INTERRUPT_RETRY_MS;
  assert(motionEnergy.shouldSleep(idleTimeout));
  assert(motionEnergy.updateMotionInterrupt(interrupt, 1, true, idleTimeout) ==
         MotionInterruptResult::Unchanged);
  assert(interrupt.clearCount == 1 && !motionEnergy.shouldSleep(2 * idleTimeout - 1));
  interrupt.succeeds = false;
  assert(motionEnergy.updateMotionInterrupt(interrupt, 2, true, 2 * idleTimeout) ==
         MotionInterruptResult::Fault);
  assert(!motionEnergy.shouldSleep(3 * idleTimeout));
  assert(motionEnergy.updateMotionInterrupt(interrupt, 2, true, 2 * idleTimeout + retryTimeout - 1) ==
         MotionInterruptResult::Unchanged);
  assert(interrupt.clearCount == 2);
  interrupt.succeeds = true;
  assert(motionEnergy.updateMotionInterrupt(interrupt, 2, true, 2 * idleTimeout + retryTimeout) ==
         MotionInterruptResult::Restored);
  assert(!motionEnergy.shouldSleep(3 * idleTimeout + retryTimeout - 1) &&
         motionEnergy.shouldSleep(3 * idleTimeout + retryTimeout));

  FakeBatteryLevelMeter batteryMeter;
  Energy energy(batteryMeter);
  uint8_t batteryLevel = 42;
  assert(energy.getBatteryLevel(batteryLevel) && batteryLevel == 0);
  batteryMeter.level = 100;
  assert(energy.getBatteryLevel(batteryLevel) && batteryLevel == 100);
  batteryMeter.level = 101;
  assert(!energy.getBatteryLevel(batteryLevel) && batteryLevel == 100);
  batteryMeter.succeeds = false;
  batteryMeter.level = 25;
  assert(!energy.getBatteryLevel(batteryLevel) && batteryLevel == 100);

  batteryMeter.succeeds = true;
  batteryMeter.level = 25;
  const int initialReads = batteryMeter.readCount;
  const uint32_t batteryRefresh = Config::Energy::BATTERY_REFRESH_MS;
  assert(energy.getCachedBatteryLevel(batteryLevel, 100) && batteryLevel == 25);
  batteryMeter.level = 50;
  assert(energy.getCachedBatteryLevel(batteryLevel, 100 + batteryRefresh - 1) && batteryLevel == 25);
  assert(batteryMeter.readCount == initialReads + 1);
  assert(energy.getCachedBatteryLevel(batteryLevel, 100 + batteryRefresh) && batteryLevel == 50);
  batteryMeter.succeeds = false;
  assert(!energy.getCachedBatteryLevel(batteryLevel, 100 + 2 * batteryRefresh) && batteryLevel == 50);
  batteryMeter.succeeds = true;
  assert(!energy.getCachedBatteryLevel(batteryLevel, 100 + 3 * batteryRefresh - 1) && batteryLevel == 50);
  assert(energy.getCachedBatteryLevel(batteryLevel, 100 + 3 * batteryRefresh) && batteryLevel == 50);

  FakeBatteryLevelMeter chargingMeter;
  Energy chargingEnergy(chargingMeter);
  const uint32_t chargingInterval = Config::Energy::CHARGING_SAMPLE_INTERVAL_MS;
  chargingMeter.voltage = 3800;
  chargingEnergy.updateChargingStatus(0);
  assert(chargingEnergy.chargingStatusAvailable() && !chargingEnergy.isCharging() &&
         !chargingEnergy.isBatteryFull());
  chargingMeter.voltage = 3815;
  chargingEnergy.updateChargingStatus(chargingInterval);
  assert(!chargingEnergy.isCharging());
  chargingMeter.voltage = 3830;
  chargingEnergy.updateChargingStatus(2 * chargingInterval);
  assert(chargingEnergy.isCharging() && !chargingEnergy.isBatteryFull());
  chargingMeter.voltage = 3830;
  chargingEnergy.updateChargingStatus(3 * chargingInterval);
  assert(chargingEnergy.isCharging());
  chargingEnergy.updateChargingStatus(4 * chargingInterval);
  assert(!chargingEnergy.isCharging());

  chargingMeter.voltage = 4185;
  chargingEnergy.updateChargingStatus(5 * chargingInterval);
  assert(!chargingEnergy.isBatteryFull());
  chargingEnergy.updateChargingStatus(6 * chargingInterval);
  assert(!chargingEnergy.isBatteryFull());
  chargingEnergy.updateChargingStatus(7 * chargingInterval);
  assert(chargingEnergy.isBatteryFull() && !chargingEnergy.isCharging());
  chargingMeter.level = 98;
  uint8_t fullBatteryLevel = 0;
  assert(chargingEnergy.getCachedBatteryLevel(fullBatteryLevel, 0) &&
         fullBatteryLevel == 100);
  chargingMeter.voltage = 4149;
  chargingEnergy.updateChargingStatus(8 * chargingInterval);
  assert(!chargingEnergy.isBatteryFull());

  chargingMeter.voltageSucceeds = false;
  chargingEnergy.updateChargingStatus(9 * chargingInterval);
  assert(!chargingEnergy.chargingStatusAvailable() && !chargingEnergy.isCharging());

  FakeMotionSensor sensor;
  Orientation orientationEstimate;
  Motion motion(sensor, orientationEstimate);
  assert(motion.clearMotionInterrupt());
  sensor.clearSucceeds = false;
  assert(!motion.clearMotionInterrupt());
  assert(sensor.clearCount == 2);
  Spatial spatial(orientationEstimate);
  FakeLightOutput output;
  std::array<Vector3, 72> positions{};
  positions.fill({0, 0, 1});
  Light light(output, spatial, motion, positions.data(), 45);
  assert(light.begin(false));
  FakeSound sound;
  Ball ball(motion, light, sound);
  Color red;
  red.red = 255;
  red.white = 42;
  Solid solid(red);

  FakeLightOutput limitedOutput;
  Light limitedLight(limitedOutput, spatial, motion, positions.data(), 1);
  assert(limitedLight.begin(true));
  LightSettings limitedSettings;
  limitedSettings.effect = LightEffectType::Solid;
  limitedSettings.red = 255;
  limitedSettings.green = 0;
  limitedSettings.blue = 0;
  for (const auto &sample : std::array<std::array<uint8_t, 2>, 6>{{
           {{0, 0}}, {{1, 0}}, {{40, 16}}, {{128, 50}}, {{254, 100}}, {{255, 100}}
       }}) {
    limitedSettings.intensity = sample[0];
    assert(limitedLight.setSettings(limitedSettings));
    assert(limitedLight.update());
    assert(limitedOutput.brightness == sample[1]);
  }

  Quaternion orientation;
  Vector3 position;
  Vector3 world;
  assert(!orientationEstimate.getOrientation(orientation));
  assert(!spatial.getWorldPosition(position, world));
  assert(ball.begin());
  assert(ball.update());
  assert(motion.getAccelerationValue().x == 0.1f);
  assert(motion.getAccelerationValue().y == 0.2f);
  assert(motion.getAccelerationValue().z == 0.9f);
  assert(motion.getGyroscopeValue().x == 1.0f);
  assert(output.showCount == 1);
  output.showCount = 0;
  assert(orientationEstimate.getOrientation(orientation));
  assert(spatial.getWorldPosition(position, world));

  LavaGlow lavaGlow;
  LED lavaPixel;
  lavaGlow.setControls(0.0f, -90.0f, 0.0f, 500);
  assert(lavaGlow.update(lavaPixel, spatial, motion.state()));
  const Color redGlow = lavaPixel.color;
  assert(redGlow.red > 0 && redGlow.green == 0 && redGlow.blue == 0);

  lavaGlow.setControls(0.0f, 90.0f, 0.0f, 500);
  assert(lavaGlow.update(lavaPixel, spatial, motion.state()));
  assert(lavaPixel.color.red > 0 && lavaPixel.color.green > 0);

  lavaGlow.setControls(-90.0f, 0.0f, 0.0f, 500);
  assert(lavaGlow.update(lavaPixel, spatial, motion.state()));
  const unsigned int lowIntensity =
      lavaPixel.color.red + lavaPixel.color.green + lavaPixel.color.blue;
  lavaGlow.setControls(90.0f, 0.0f, 0.0f, 500);
  assert(lavaGlow.update(lavaPixel, spatial, motion.state()));
  const unsigned int highIntensity =
      lavaPixel.color.red + lavaPixel.color.green + lavaPixel.color.blue;
  assert(lowIntensity > 0 && highIntensity > lowIntensity);

  lavaGlow.setControls(0.0f, 0.0f, 0.0f, 0);
  assert(lavaGlow.update(lavaPixel, spatial, motion.state()));
  const unsigned int firstGlow =
      lavaPixel.color.red + lavaPixel.color.green + lavaPixel.color.blue;
  lavaGlow.setControls(0.0f, 0.0f, 0.0f, 1000);
  assert(lavaGlow.update(lavaPixel, spatial, motion.state()));
  const unsigned int laterGlow =
      lavaPixel.color.red + lavaPixel.color.green + lavaPixel.color.blue;
  assert(firstGlow != laterGlow);

  lavaGlow.setControls(0.0f, 0.0f, 0.0f, 500);
  assert(lavaGlow.update(lavaPixel, spatial, motion.state()));
  const unsigned int slowGlow =
      lavaPixel.color.red + lavaPixel.color.green + lavaPixel.color.blue;
  lavaGlow.setControls(0.0f, 0.0f, 90.0f, 500);
  assert(lavaGlow.update(lavaPixel, spatial, motion.state()));
  const unsigned int fastGlow =
      lavaPixel.color.red + lavaPixel.color.green + lavaPixel.color.blue;
  assert(slowGlow != fastGlow);

  assert(light.update());
  assert(output.showCount == 1);
  LightSettings lightSettings;
  lightSettings.effect = LightEffectType::Solid;
  lightSettings.red = 255;
  lightSettings.green = 0;
  lightSettings.blue = 0;
  lightSettings.intensity = 15;
  assert(light.setSettings(lightSettings));
  light.applyConnectionState(true);
  assert(light.update());
  assert(output.showCount == 2);
  assert(output.brightness == 6);
  for (size_t i = 0; i < output.pixels.size(); ++i) {
    assert(output.pixels[i].red == (i < 45 ? 255 : 0));
    assert(output.pixels[i].white == 0);
  }

  LED solidLed;
  assert(solid.update(solidLed, spatial, motion.state()));
  assert(solidLed.color.white == 42);
  lightSettings.enabled = false;
  assert(light.setSettings(lightSettings));
  assert(light.update());
  assert(output.showCount == 3);
  for (const Color &pixel : output.pixels) {
    assert(pixel.red == 0 && pixel.white == 0);
  }

  Light allLeds(output, spatial, motion, positions.data(), positions.size());
  assert(allLeds.begin(true));
  lightSettings.enabled = true;
  assert(allLeds.setSettings(lightSettings));
  assert(allLeds.update());
  assert(output.pixels[71].red == 255);
  Light tooMany(output, spatial, motion, positions.data(), 73);
  assert(!tooMany.begin(true));
  assert(!tooMany.update());
  Light noPositions(output, spatial, motion, nullptr, 1);
  assert(!noPositions.begin(true));
  assert(noPositions.setSettings(lightSettings));
  assert(!noPositions.update());
  noPositions.updateStatus(true, 500);
  assert(!noPositions.update());

  assert(sound.update());
  sound.succeeds = false;
  assert(!sound.update());
  sound.succeeds = true;

  sound.updateCount = 0;
  assert(light.setSettings(lightSettings));
  const int previousShows = output.showCount;
  sound.observedOutput = &output;
  assert(ball.update());
  assert(sound.showCountAtUpdate == previousShows);
  assert(output.showCount == previousShows + 1);
  assert(sound.updateCount == 1);

  sound.succeeds = false;
  assert(!ball.update());
  sound.succeeds = true;

  sound.updateCount = 0;
  lightSettings.effect = LightEffectType::HorizontalSplit;
  assert(light.setSettings(lightSettings));
  const MotionSample previousSample = sensor.nextSample;
  sensor.nextSample.gyroscope.x = std::numeric_limits<float>::quiet_NaN();
  assert(!ball.update());
  assert(sound.updateCount == 1);
  sensor.nextSample = previousSample;

  sensor.readSucceeds = false;
  sound.updateCount = 0;
  const int showsBeforeFailedRead = output.showCount;
  assert(!ball.update());
  assert(output.showCount == showsBeforeFailedRead);
  assert(sound.updateCount == 0);
  assert(!orientationEstimate.getOrientation(orientation));

  FakeMotionSensor orientationSensor;
  orientationSensor.nextSample.acceleration.x = 0.0f;
  orientationSensor.nextSample.acceleration.y = 0.0f;
  orientationSensor.nextSample.acceleration.z = 1.0f;
  orientationSensor.nextSample.gyroscope = Vector3{};
  orientationSensor.nextSample.timestampMs = UINT32_MAX - 40;
  Orientation orientationEstimate2;
  Motion orientationMotion(orientationSensor, orientationEstimate2);
  Spatial orientationSpatial(orientationEstimate2);
  assert(orientationMotion.begin());
  assert(orientationMotion.update());

  Vector3 localY;
  localY.y = 1.0f;
  orientationSensor.nextSample.acceleration.z = 2.0f;
  orientationSensor.nextSample.gyroscope.x = 90.0f;
  for (int i = 0; i < 100; ++i) {
    assert(orientationMotion.update());
  }
  assert(orientationSpatial.getWorldPosition(localY, world));
  assert(std::fabs(world.y) < 0.01f);
  assert(std::fabs(world.z - 1.0f) < 0.01f);
  assert(orientationEstimate2.getOrientation(orientation));
  const float quaternionNorm =
      std::sqrt(orientation.w * orientation.w + orientation.x * orientation.x +
                orientation.y * orientation.y + orientation.z * orientation.z);
  assert(std::fabs(quaternionNorm - 1.0f) < 0.001f);

  orientationSensor.nextSample.acceleration.z = 1.0f;
  orientationSensor.nextSample.gyroscope.x = 0.0f;
  for (int i = 0; i < 300; ++i) {
    assert(orientationMotion.update());
  }
  assert(orientationSpatial.getWorldPosition(localY, world));
  assert(std::fabs(world.z) < 0.01f);

  assert(orientationMotion.begin());
  orientationSensor.nextSample.acceleration.z = -1.0f;
  assert(orientationMotion.update());
  Vector3 localZ;
  localZ.z = 1.0f;
  assert(orientationSpatial.getWorldPosition(localZ, world));
  assert(std::fabs(world.z + 1.0f) < 0.001f);

  FakeLightOutput orientationOutput;
  const Vector3 orientationPositions[] = {localZ, {0, 0, -1}};
  Light orientationLight(orientationOutput, orientationSpatial, orientationMotion,
                         orientationPositions, 2);
  assert(orientationLight.begin(true));
  LightSettings orientationSettings;
  orientationSettings.red = 255;
  orientationSettings.green = 0;
  orientationSettings.blue = 0;
  assert(orientationLight.setSettings(orientationSettings));
  localZ.z = -1.0f;
  assert(orientationLight.update());
  assert(orientationOutput.pixels[0].red == 0);
  assert(orientationOutput.pixels[1].red == 255);

  assert(orientationMotion.begin());
  orientationSensor.nextSample.acceleration.z = 0.0f;
  assert(orientationMotion.update());
  assert(!orientationEstimate2.getOrientation(orientation));

  orientationSensor.nextSample.acceleration.z = 1.0f;
  assert(orientationMotion.update());
  orientationSensor.nextSample.timestampMs += 300;
  orientationSensor.nextSample.acceleration.x = 1.0f;
  orientationSensor.nextSample.acceleration.z = 0.0f;
  assert(orientationMotion.update());
  Vector3 localX;
  localX.x = 1.0f;
  assert(orientationSpatial.getWorldPosition(localX, world));
  assert(std::fabs(world.z - 1.0f) < 0.001f);

  orientationSensor.nextSample.gyroscope.x =
      std::numeric_limits<float>::quiet_NaN();
  assert(orientationMotion.update());
  assert(!orientationEstimate2.getOrientation(orientation));

  FakeMotionSensor mappedSensor;
  mappedSensor.nextSample.acceleration.x = 0.0f;
  mappedSensor.nextSample.acceleration.y = 0.0f;
  mappedSensor.nextSample.acceleration.z = 1.0f;
  mappedSensor.nextSample.gyroscope = Vector3{};
  Orientation mappedOrientation;
  Motion mappedMotion(mappedSensor, mappedOrientation);
  Spatial mappedSpatial(mappedOrientation);
  FakeLightOutput mappedOutput;
  Light mappedLight(mappedOutput, mappedSpatial, mappedMotion, LED_POSITIONS, LED_POSITION_COUNT);
  HorizontalSplit mappedSplit(red, Color{});
  assert(mappedLight.begin(true));
  LightSettings mappedSettings;
  mappedSettings.effect = LightEffectType::HorizontalSplit;
  mappedSettings.red = 255;
  mappedSettings.green = 0;
  mappedSettings.blue = 0;
  assert(mappedLight.setSettings(mappedSettings));
  assert(!mappedLight.update());
  assert(mappedOutput.showCount == 0);

  assert(mappedMotion.begin());
  assert(mappedMotion.update());
  assert(mappedLight.update());
  for (size_t i = 0; i < LED_POSITION_COUNT; ++i) {
    assert(mappedOutput.pixels[i].red == (i >= 9 ? 255 : 0));
  }

  HorizontalSplit fadingSplit({255, 0, 64, 200}, {0, 200, 64, 0});
  LED fadingLed;
  fadingLed.hasPosition = true;
  const float fadeHeights[] = {-1.0f, 0.0f, 0.0375f, 0.075f,
                               0.1125f, 0.15f, 1.0f};
  const uint8_t expectedRed[] = {0, 0, 40, 128, 215, 255, 255};
  const uint8_t expectedGreen[] = {200, 200, 169, 100, 31, 0, 0};
  const uint8_t expectedWhite[] = {0, 0, 31, 100, 169, 200, 200};
  for (size_t i = 0; i < 7; ++i) {
    fadingLed.position.z = fadeHeights[i];
    assert(fadingSplit.update(fadingLed, mappedSpatial, mappedMotion.state()));
    assert(fadingLed.color.red == expectedRed[i]);
    assert(fadingLed.color.green == expectedGreen[i]);
    assert(fadingLed.color.blue == 64);
    assert(fadingLed.color.white == expectedWhite[i]);
  }
  const float lowerHeights[] = {-1.0f, -0.15f, -0.019f, -0.001f, 0.0f};
  for (float height : lowerHeights) {
    fadingLed.position.z = height;
    assert(mappedSplit.update(fadingLed, mappedSpatial, mappedMotion.state()));
    assert(fadingLed.color.red == 0 && fadingLed.color.green == 0);
    assert(fadingLed.color.blue == 0 && fadingLed.color.white == 0);
  }
  fadingLed.hasPosition = false;
  assert(!fadingSplit.update(fadingLed, mappedSpatial, mappedMotion.state()));

  mappedSensor.nextSample.acceleration.x = 0.0f;
  mappedSensor.nextSample.acceleration.z = -1.0f;
  assert(mappedMotion.begin());
  assert(mappedMotion.update());
  assert(mappedLight.update());
  for (size_t i = 0; i < LED_POSITION_COUNT; ++i) {
    assert(mappedOutput.pixels[i].red == (i < 9 ? 255 : 0));
  }
}
