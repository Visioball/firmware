#include <Arduino.h>

#include "debug/SerialLogging.h"
#include "Ball.h"
#include "configuration/config.h"
#include "light/Light.h"
#include "light/LEDPositions.h"
#include "light/LEDOutput.h"
#include "motion/Motion.h"
#include "debug/DebugLogger.h"

#ifdef VISIOBALL_BMI270
#include <esp_system.h>
#include <esp_timer.h>
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
#include <driver/rtc_io.h>
#endif
#include "sound/I2sOutput.h"
#include "sound/Sound.h"
#include "connections/ble.h"
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
#include "connections/OtaAccessPoint.h"
#endif
#include "energy/Energy.h"
#include "motion/sensors/Bmi270Sensor.h"
#else
#include <Wire.h>
#include "motion/sensors/MPU9250Sensor.h"
#endif

namespace
{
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
  Light light(lightOutput, spatial, motion, ACTIVE_LED_POSITIONS, ACTIVE_LED_COUNT);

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
  class DisabledAudio final : public ISound
  {
  public:
    bool update() override { return true; }
  };
  DisabledAudio sound;
  uint32_t lastSampleTime = 0;
  uint32_t lastPrintTime = 0;
#endif

  Ball ball(motion, light, sound);

  bool updateBall()
  {
#ifdef VISIOBALL_BMI270
    const int64_t startUs = debug.chainMeasurementRunning() ? esp_timer_get_time() : 0;
    const bool motionUpdated = motion.update();
    const int64_t motionReadyUs = startUs ? esp_timer_get_time() : 0;
    if (motionUpdated)
    {
      sound.updateMotion(motion.state(), millis(), startUs);
      const int64_t audioReadyUs = startUs ? esp_timer_get_time() : 0;
      const bool soundUpdated = sound.update();
      const bool lightUpdated = light.update();
      const bool outputsUpdated = soundUpdated && lightUpdated;
      if (startUs)
      {
        debug.recordChainUpdate(startUs, motionReadyUs, audioReadyUs, esp_timer_get_time(),
                                outputsUpdated);
      }
      if (outputsUpdated)
        return true;
    }
    else if (startUs)
    {
      debug.recordChainUpdate(startUs, motionReadyUs, motionReadyUs, motionReadyUs, false);
    }
#else
    if (ball.update())
      return true;
#endif
    if (light.isStartupEffectActive())
    {
      if (!light.update())
      {
        LOG_PRINTLN("Ball update failed; startup battery display failed, clearing LEDs.");
        light.clear();
      }
      else
      {
        LOG_PRINTLN("Ball update failed; continuing startup battery display.");
      }
    }
    else
    {
      LOG_PRINTLN("Ball update failed; clearing LEDs.");
      light.clear();
    }
    return false;
  }

#ifdef VISIOBALL_BMI270
  void IRAM_ATTR onMotionInterrupt()
  {
    hardwareIsrCounter = hardwareIsrCounter + 1;
#ifndef VISIOBALL_ESP32_S3_DEVKITC1_V11
    sound.triggerMotionInterrupt(esp_timer_get_time());
#endif
  }

  void runSoundTask(void *)
  {
    debug.printTaskStarted("Sound DSP", xPortGetCoreID(), uxTaskPriorityGet(nullptr));
    sound.renderTaskLoop();
    vTaskDelete(nullptr);
  }

  void updateConnectionsAndStatus()
  {
    bleController.applyConfiguration();
    const bool audioEnabled = IsPlayingBLE();
    sound.setEnabled(audioEnabled);
    bool chargerConnected = false;
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    energy.updateChargingStatus(millis());
    const bool charging = energy.isCharging();
    chargerConnected = digitalRead(Config::Pins::CHARGING_DETECT) == HIGH;
    const CommunicationProtocol::DeviceStatus status =
        bleController.deviceStatus(energy.chargingStatusAvailable(), charging);
#else
    const CommunicationProtocol::DeviceStatus status = bleController.deviceStatus(false, false);
#endif
    sound.updateStatusSounds(chargerConnected, bleClientConnected(),
                             status.batteryAvailable, status.batteryLevel, millis());
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    digitalWrite(Config::Pins::MAX98357_SD,
                 audioEnabled || sound.statusSoundActive() ? HIGH : LOW);
#endif
    bleController.updateConnection(millis());
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    light.updateStatus(charging, millis());
    const bool audioActive = sound.getMasterVolume() > 0.0f &&
                             (audioEnabled || sound.statusSoundActive());
    energy.updateLoadPower(
        light.needsOutputPower(), audioActive);
#endif
    publishDeviceStatus(status);
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    OtaAccessPoint::update();
    publishOtaStatus(OtaAccessPoint::active());
#endif
  }

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
  void updatePowerManagement()
  { // restruct to seperate class/file for clarity?
    const MotionInterruptResult interruptResult = energy.updateMotionInterrupt(
        motion, hardwareIsrCounter, digitalRead(Config::Pins::BMI270_INT1) == HIGH, millis());
    if (interruptResult == MotionInterruptResult::Fault)
    {
      LOG_PRINTLN("[ENERGY] Motion interrupt unavailable; deep sleep disabled.");
    }
    else if (interruptResult == MotionInterruptResult::Restored)
    {
      LOG_PRINTLN("[ENERGY] Motion interrupt restored.");
    }
    if (energy.shouldSleep(millis()) && !bleClientConnected() &&
        !OtaAccessPoint::active())
    {
      digitalWrite(Config::Pins::MAX98357_SD, LOW);
      energy.updateLoadPower(false, false);
      light.clear();
      if (!sensor.prepareForDeepSleep())
      {
        LOG_PRINTLN("[ENERGY] Deep sleep cancelled; BMI270 low-power wake setup failed.");
        energy.recordActivity(millis());
        return;
      }
      if (!energy.enterDeepSleep(Config::Pins::BMI270_INT1))
      {
        if (!sensor.restoreAfterFailedDeepSleep())
        {
          LOG_PRINTLN("[ENERGY] BMI270 could not be restored after failed deep sleep.");
        }
        energy.recordActivity(millis());
      }
    }
  }
#endif

  void runSystemTask(void *)
  {
    static_assert(pdMS_TO_TICKS(Config::System::TASK_DELAY_MS) > 0,
                  "System task delay must be at least one RTOS tick");
    debug.printTaskStarted("System", xPortGetCoreID(), uxTaskPriorityGet(nullptr));
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    energy.beginMotionMonitoring(millis(), hardwareIsrCounter);
    uint8_t percent = 0;
    const uint32_t now = millis();
    if (!energy.getCachedBatteryLevel(percent, now))
    {
      LOG_PRINTLN("[BATTERY] Startup indication skipped; battery level unavailable");
    }
    else if (!light.startStartupBatteryEffect(percent, millis()))
    {
      LOG_PRINTLN("[BATTERY] Startup indication could not be started");
    }
#endif
    while (true)
    {
      updateConnectionsAndStatus();
      if (!updateBall())
      {
        sound.resetRollingSpeed();
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
        energy.recordActivity(millis());
#endif
      }
      debug.update();
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
      updatePowerManagement();
#endif
      vTaskDelay(pdMS_TO_TICKS(Config::System::TASK_DELAY_MS));
    }
  }
#endif
  void beginBoard()
  {
    Serial.begin(115200);
#ifdef VISIOBALL_BMI270
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    pinMode(Config::Pins::CHARGING_DETECT, INPUT);
    OtaAccessPoint::begin();
    pinMode(Config::Pins::MAX98357_SD, OUTPUT);
    digitalWrite(Config::Pins::MAX98357_SD, LOW);
    energy.beginLoadPower();
    const esp_err_t rtcResult = rtc_gpio_deinit(static_cast<gpio_num_t>(Config::Pins::BMI270_INT1));
    if (rtcResult != ESP_OK)
    {
      LOG_PRINTF("[SYSTEM] Cannot release INT1 RTC pin: %s\n", esp_err_to_name(rtcResult));
      while (true)
        delay(1000);
    }
#endif
    debug.printStartupBanner(static_cast<int>(esp_reset_reason()));
#else
    Wire.begin(Config::Pins::MPU9250_SDA, Config::Pins::MPU9250_SCL);
#endif
  }

  void beginLightOutput()
  {
    lightOutput.begin();
  }

  void beginBall()
  {
    if (!ball.begin())
    {
      LOG_PRINTLN("Motion sensor initialization failed.");
      while (true)
        delay(1000);
    }
#ifdef VISIOBALL_BMI270
    const bool connectionAllowsLight = bleLinkState() != BleLinkState::Disconnected;
#else
    const bool connectionAllowsLight = true;
#endif
    if (!light.begin(connectionAllowsLight))
    {
      LOG_PRINTLN("LED position configuration failed.");
      while (true)
        delay(1000);
    }
    LOG_PRINTLN("Light effect: HorizontalSplit.");
  }

  void beginServices()
  {
#ifdef VISIOBALL_BMI270
    sound.setEnabled(false);
    if (!sound.begin())
    {
      LOG_PRINTLN("[SYSTEM] Fatal startup error; tasks were not started");
      while (true)
        delay(1000);
    }
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    energy.updateLoadPower(false,
                           sound.getMasterVolume() > 0.0f && sound.statusSoundActive());
    energy.updateChargingStatus(millis());
    const bool bleStarted = bleController.begin(energy.chargingStatusAvailable(), energy.isCharging());
#else
    const bool bleStarted = bleController.begin(false, false);
#endif
    if (!bleStarted)
    {
      while (true)
        delay(1000);
    }
    pinMode(Config::Pins::BMI270_INT1, INPUT_PULLDOWN);
    attachInterrupt(digitalPinToInterrupt(Config::Pins::BMI270_INT1), onMotionInterrupt, RISING);
    SerialLogging::finishStartup();
    const BaseType_t soundStarted = xTaskCreatePinnedToCore(
        runSoundTask, "SoundDspTask", 16384, nullptr, configMAX_PRIORITIES - 1, nullptr, 1);
    const BaseType_t systemStarted = xTaskCreatePinnedToCore(
        runSystemTask, "SystemCoreTask", 8192, nullptr, 2, nullptr, 0);
    if (soundStarted != pdPASS || systemStarted != pdPASS)
    {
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

} // namespace

void setup()
{
  beginBoard();
  beginLightOutput();
  beginBall();
  beginServices();
}

void loop()
{
#ifdef VISIOBALL_BMI270
  vTaskDelay(pdMS_TO_TICKS(1000));
#else
  if (Serial.available())
    SerialLogging::handleCommand(static_cast<char>(Serial.read()));
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastSampleTime) < SAMPLE_INTERVAL_MS)
  {
    delay(1);
    return;
  }
  lastSampleTime = now;
  light.updateStatus(false, now);
  if (!updateBall())
  {
    delay(PRINT_INTERVAL_MS);
    return;
  }
  if (!SerialLogging::enabled())
    return;
  if (static_cast<uint32_t>(now - lastPrintTime) < PRINT_INTERVAL_MS)
    return;
  lastPrintTime = now;
  DebugLogger::printMotion(motion, orientationEstimate);
#endif
}
