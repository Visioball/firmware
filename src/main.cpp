#include <Arduino.h>
#include <math.h>

#include "SerialLogging.h"
#include "Ball.h"
#include "configuration/config.h"
#include "actuators/light/LEDPositions.h"
#include "actuators/light/LEDOutput.h"

#ifdef VISIOBALL_BMI270
#include <esp_system.h>
#include <esp_timer.h>
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
#include <driver/rtc_io.h>
#endif
#include "actuators/sound/I2sOutput.h"
#include "actuators/sound/Sound.h"
#include "connections/ble.h"
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
#include "connections/OtaAccessPoint.h"
#endif
#include "debug/DebugLogger.h"
#include "energy/Energy.h"
#include "sensors/Bmi270Sensor.h"
#else
#include <Wire.h>
#include "sensors/MPU9250Sensor.h"
#endif

namespace {
#ifdef VISIOBALL_BMI270
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
constexpr uint8_t LED_PIN_1 = Config::Pins::LED_DATA_1;
constexpr uint8_t LED_PIN_2 = Config::Pins::LED_DATA_2;
constexpr size_t ACTIVE_LED_COUNT = FUSION_LED_POSITION_COUNT;
const Vector3 *const ACTIVE_LED_POSITIONS = LED_POSITIONS_FUSION;
#else
constexpr uint8_t LED_PIN = Config::Pins::LED_DATA;
constexpr size_t ACTIVE_LED_COUNT = FUSION_LED_POSITION_COUNT;
const Vector3 *const ACTIVE_LED_POSITIONS = LED_POSITIONS_FUSION;
#endif
Bmi270Sensor sensor;
#else
constexpr uint8_t LED_PIN = Config::Pins::LED_DATA;
constexpr uint8_t IMU_ADDRESS = 0x68;
constexpr uint32_t SAMPLE_INTERVAL_MS = 10;
constexpr uint32_t PRINT_INTERVAL_MS = 250;
constexpr size_t ACTIVE_LED_COUNT = LED_POSITION_COUNT;
const Vector3 *const ACTIVE_LED_POSITIONS = LED_POSITIONS;
MPU9250Sensor sensor(Wire, IMU_ADDRESS);
#endif

#ifdef VISIOBALL_BMI270
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
Adafruit_NeoPixel strip1(ACTIVE_LED_COUNT, LED_PIN_1,
                         NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel strip2(FUSION_LEDS_PER_STRING, LED_PIN_2,
                         NEO_GRB + NEO_KHZ800);
LEDOutput lightOutput = Config::Light::SECOND_OUTPUT_ENABLED
                           ? LEDOutput(strip1, strip2, FUSION_LEDS_PER_STRING)
                           : LEDOutput(strip1);
#else
Adafruit_NeoPixel strip(ACTIVE_LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
LEDOutput lightOutput(strip);
#endif
#else
Adafruit_NeoPixel strip(ACTIVE_LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
LEDOutput lightOutput(strip);
#endif
Orientation orientationEstimate;
Spatial spatial(orientationEstimate);
Motion motion(sensor, orientationEstimate);
Light light(lightOutput, spatial, motion, ACTIVE_LED_COUNT);

#ifdef VISIOBALL_BMI270
I2sOutput audioOutput;
Sound sound(audioOutput);
volatile uint32_t hardwareIsrCounter = 0;
DebugLogger debug(sound, sensor, motion, hardwareIsrCounter);
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
DevKitBatteryLevelMeter batteryLevelMeter(Config::Pins::BATTERY_ADC);
Energy energy(batteryLevelMeter);
#else
Energy energy;
#endif
BleController bleController(sound, light, energy);
#else
class DisabledAudio final : public IActuator {
public:
  bool update() override { return true; }
};
DisabledAudio sound;
uint32_t lastSampleTime = 0;
uint32_t lastPrintTime = 0;
#endif

Ball ball(motion, light, sound);

#ifdef VISIOBALL_BMI270
void updateAudioMotion(uint32_t now, int64_t measurementStartUs) {
  const MotionState &state = motion.state();
  static bool rollingSpeedUnavailable = false;
  static bool linearAccelerationUnavailable = false;
  static bool angularSpeedUnavailable = false;
  if (!state.angularSpeedValid) {
    if (!angularSpeedUnavailable) {
      LOG_PRINTLN("[MOTION] Angular speed unavailable; synth uses stationary speed.");
      angularSpeedUnavailable = true;
    }
  } else {
    angularSpeedUnavailable = false;
  }
  if (!state.rollingSpeedValid) {
    if (!rollingSpeedUnavailable) {
      LOG_PRINTLN("[MOTION] Rolling speed unavailable; audio uses stationary speed.");
      rollingSpeedUnavailable = true;
    }
  } else {
    rollingSpeedUnavailable = false;
  }
  if (!state.linearAccelerationValid) {
    if (!linearAccelerationUnavailable) {
      LOG_PRINTLN("[MOTION] Linear acceleration unavailable; SF2 uses rolling speed only.");
      linearAccelerationUnavailable = true;
    }
  } else {
    linearAccelerationUnavailable = false;
  }
  sound.updateMotion(state, now, measurementStartUs);
}
#endif

bool updateBall() {
#ifdef VISIOBALL_BMI270
  const int64_t startUs = debug.chainMeasurementRunning() ? esp_timer_get_time() : 0;
  const bool motionUpdated = ball.updateMotion();
  const int64_t motionReadyUs = startUs ? esp_timer_get_time() : 0;
  if (motionUpdated) {
    updateAudioMotion(millis(), startUs);
    const int64_t audioReadyUs = startUs ? esp_timer_get_time() : 0;
    const bool actuatorsUpdated = ball.updateActuators();
    if (startUs) {
      debug.recordChainUpdate(startUs, motionReadyUs, audioReadyUs, esp_timer_get_time(),
                              actuatorsUpdated);
    }
    if (actuatorsUpdated) return true;
  } else if (startUs) {
    debug.recordChainUpdate(startUs, motionReadyUs, motionReadyUs, motionReadyUs, false);
  }
#else
  if (ball.update()) return true;
#endif
  LOG_PRINTLN("Ball update failed; clearing LEDs.");
  light.clear();
  return false;
}

#ifdef VISIOBALL_BMI270
void IRAM_ATTR onMotionInterrupt() {
  hardwareIsrCounter = hardwareIsrCounter + 1;
#ifndef VISIOBALL_ESP32_S3_DEVKITC1_V11
  sound.triggerMotionInterrupt(esp_timer_get_time());
#endif
}

void runSoundTask(void*) {
  debug.printTaskStarted("Sound DSP", xPortGetCoreID(), uxTaskPriorityGet(nullptr));
  sound.renderTaskLoop();
  vTaskDelete(nullptr);
}

void runSystemTask(void*) {
  static_assert(pdMS_TO_TICKS(Config::System::TASK_DELAY_MS) > 0,
                "System task delay must be at least one RTOS tick");
  debug.printTaskStarted("System", xPortGetCoreID(), uxTaskPriorityGet(nullptr));
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  energy.beginMotionMonitoring(millis(), hardwareIsrCounter);
#endif
  while (true) {
    bleController.applyConfiguration();
    const bool audioEnabled = IsPlayingBLE();
    sound.setEnabled(audioEnabled);
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    const bool charging = digitalRead(Config::Pins::CHARGING_DETECT) == HIGH;
    const CommunicationProtocol::DeviceStatus status = bleController.deviceStatus(true, charging);
#else
    const CommunicationProtocol::DeviceStatus status = bleController.deviceStatus(false, false);
#endif
    sound.updateStatusSounds(status.chargingAvailable && status.charging, bleClientConnected(),
                             status.batteryAvailable, status.batteryLevel, millis());
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    digitalWrite(Config::Pins::MAX98357_SD,
                 audioEnabled || sound.statusSoundActive() ? HIGH : LOW);
#endif
    bleController.updateConnection(millis());
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    light.updateStatus(charging, bleClientConnected(), millis());
#endif
    publishDeviceStatus(status);
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    OtaAccessPoint::update();
#endif
    if (!updateBall()) {
      sound.resetRollingSpeed();
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
      energy.recordActivity(millis());
#endif
    }
    debug.update();
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    const MotionInterruptResult interruptResult = energy.updateMotionInterrupt(
        sensor, hardwareIsrCounter, digitalRead(Config::Pins::BMI270_INT1) == HIGH, millis());
    if (interruptResult == MotionInterruptResult::Fault) {
      LOG_PRINTLN("[ENERGY] Motion interrupt unavailable; deep sleep disabled.");
    } else if (interruptResult == MotionInterruptResult::Restored) {
      LOG_PRINTLN("[ENERGY] Motion interrupt restored.");
    }
    if (energy.shouldSleep(millis()) && !bleClientConnected() &&
        !OtaAccessPoint::active()) {
      digitalWrite(Config::Pins::MAX98357_SD, LOW);
      light.clear();
      if (!energy.enterDeepSleep(Config::Pins::BMI270_INT1)) {
        energy.recordActivity(millis());
      }
    }
#endif
    vTaskDelay(pdMS_TO_TICKS(Config::System::TASK_DELAY_MS));
  }
}
#endif
} // namespace

void setup() {
  Serial.begin(115200);
#ifdef VISIOBALL_BMI270
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  pinMode(Config::Pins::CHARGING_DETECT, INPUT);
  OtaAccessPoint::begin();
  pinMode(Config::Pins::MAX98357_SD, OUTPUT);
  digitalWrite(Config::Pins::MAX98357_SD, LOW);
  const esp_err_t rtcResult = rtc_gpio_deinit(static_cast<gpio_num_t>(Config::Pins::BMI270_INT1));
  if (rtcResult != ESP_OK) {
    LOG_PRINTF("[SYSTEM] Cannot release INT1 RTC pin: %s\n", esp_err_to_name(rtcResult));
    while (true) delay(1000);
  }
#endif
  debug.printStartupBanner(static_cast<int>(esp_reset_reason()));
#else
  Wire.begin(Config::Pins::MPU9250_SDA, Config::Pins::MPU9250_SCL);
#endif
#ifdef VISIOBALL_BMI270
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  strip1.begin();
  strip1.clear();
  strip1.show();
  if (Config::Light::SECOND_OUTPUT_ENABLED) {
    strip2.begin();
    strip2.clear();
    strip2.show();
  }
  uint8_t percent = 0;
  if (energy.getCachedBatteryLevel(percent, millis())) {
    light.showStartupBatteryLevel(percent);
  } else {
    LOG_PRINTLN("[BATTERY] Startup indication skipped; battery level unavailable");
  }
#else
  strip.begin();
  strip.clear();
  strip.show();
#endif
#else
  strip.begin();
  strip.clear();
  strip.show();
#endif
  if (!ball.begin()) {
    LOG_PRINTLN("Motion sensor initialization failed.");
    while (true) delay(1000);
  }
#ifdef VISIOBALL_BMI270
  const bool connectionAllowsLight = bleLinkState() != BleLinkState::Disconnected;
#else
  const bool connectionAllowsLight = true;
#endif
  if (!light.begin(ACTIVE_LED_POSITIONS, connectionAllowsLight)) {
    LOG_PRINTLN("LED position configuration failed.");
    while (true) delay(1000);
  }
  LOG_PRINTLN("Light effect: HorizontalSplit.");

#ifdef VISIOBALL_BMI270
  sound.setEnabled(false);
  if (!sound.begin()) {
    LOG_PRINTLN("[SYSTEM] Fatal startup error; tasks were not started");
    while (true) delay(1000);
  }
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  const bool bleStarted = bleController.begin(true, digitalRead(Config::Pins::CHARGING_DETECT) == HIGH);
#else
  const bool bleStarted = bleController.begin(false, false);
#endif
  if (!bleStarted) {
    while (true) delay(1000);
  }
  pinMode(Config::Pins::BMI270_INT1, INPUT_PULLDOWN);
  attachInterrupt(digitalPinToInterrupt(Config::Pins::BMI270_INT1), onMotionInterrupt, RISING);
  SerialLogging::finishStartup();
  const BaseType_t soundStarted = xTaskCreatePinnedToCore(
      runSoundTask, "SoundDspTask", 16384, nullptr, configMAX_PRIORITIES - 1, nullptr, 1);
  const BaseType_t systemStarted = xTaskCreatePinnedToCore(
      runSystemTask, "SystemCoreTask", 8192, nullptr, 2, nullptr, 0);
  if (soundStarted != pdPASS || systemStarted != pdPASS) {
    SerialLogging::setEnabled(true);
    LOG_PRINTLN("[SYSTEM] Fatal: cannot create firmware tasks");
    LOG_FLUSH();
    esp_restart();
  }
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  OtaAccessPoint::confirmBoot();
#endif
#else
  LOG_PRINTLN("MPU9250 ready.");
  SerialLogging::finishStartup();
  lastSampleTime = millis();
  lastPrintTime = lastSampleTime;
#endif
}

void loop() {
#ifdef VISIOBALL_BMI270
  vTaskDelay(pdMS_TO_TICKS(1000));
#else
  if (Serial.available()) SerialLogging::handleCommand(static_cast<char>(Serial.read()));
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastSampleTime) < SAMPLE_INTERVAL_MS) {
    delay(1);
    return;
  }
  lastSampleTime = now;
  if (!updateBall()) {
    delay(PRINT_INTERVAL_MS);
    return;
  }
  if (!SerialLogging::enabled()) return;
  if (static_cast<uint32_t>(now - lastPrintTime) < PRINT_INTERVAL_MS) return;
  lastPrintTime = now;
  const Vector3 &acceleration = motion.getAccelerationValue();
  const Vector3 &gyroscope = motion.getGyroscopeValue();
  const float magnitude = sqrtf(acceleration.x * acceleration.x +
                                acceleration.y * acceleration.y +
                                acceleration.z * acceleration.z);
  LOG_PRINTF("Accel (g): X % .3f Y % .3f Z % .3f | "
                "Gyro (deg/s): X % .2f Y % .2f Z % .2f",
                acceleration.x, acceleration.y, acceleration.z,
                gyroscope.x, gyroscope.y, gyroscope.z);
  if (magnitude > 0.0f) {
    LOG_PRINTF(" | Accel direction: X % .3f Y % .3f Z % .3f",
                  acceleration.x / magnitude, acceleration.y / magnitude,
                  acceleration.z / magnitude);
  } else {
    LOG_PRINT(" | Accel direction unavailable");
  }
  Quaternion orientation;
  if (orientationEstimate.getOrientation(orientation)) {
    LOG_PRINTF(" | Orientation (w,x,y,z): %.3f %.3f %.3f %.3f",
                  orientation.w, orientation.x, orientation.y, orientation.z);
  } else {
    LOG_PRINT(" | Orientation unavailable");
  }
  LOG_PRINTLN();
#endif
}
