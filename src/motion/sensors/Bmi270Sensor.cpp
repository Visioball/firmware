#include "Bmi270Sensor.h"
#include "debug/SerialLogging.h"
#include "../../configuration/config.h"
#include <SPI.h>

namespace {
constexpr uint32_t SPI_CLOCK_FREQUENCY = 10000000;
}

bool Bmi270Sensor::begin() {
    sensorConnected = false;

    LOG_PRINTLN("\n========================================");
    LOG_PRINTLN("[BMI270] Initializing Motion Sensor via high-speed SPI...");

    pinMode(Config::Pins::BMI270_CS, OUTPUT);
    digitalWrite(Config::Pins::BMI270_CS, HIGH);
    delay(10);

    SPI.begin(Config::Pins::SPI_SCK, Config::Pins::SPI_MISO, Config::Pins::SPI_MOSI, Config::Pins::BMI270_CS);
    delay(5);

    int8_t status = bmi.beginSPI(Config::Pins::BMI270_CS, SPI_CLOCK_FREQUENCY, SPI);
    if (status != BMI2_OK) {
        LOG_PRINTF("[BMI270] 10 MHz returned %d, attempting 4 MHz fallback...\n", status);
        status = bmi.beginSPI(Config::Pins::BMI270_CS, 4000000, SPI);
    }

    if (status != BMI2_OK) {
        LOG_PRINTF("[BMI270 ERROR] Init failed (error code: %d)\n", status);
        return false;
    }

    bmi2_sens_config gyroConfig{};
    gyroConfig.type = BMI2_GYRO;
    status = bmi.getConfig(&gyroConfig);
    if (status == BMI2_OK && gyroConfig.cfg.gyr.range != BMI2_GYR_RANGE_2000) {
        gyroConfig.cfg.gyr.range = BMI2_GYR_RANGE_2000;
        status = bmi.setConfig(gyroConfig);
    }
    if (status != BMI2_OK) {
        LOG_PRINTF("[BMI270 ERROR] Unable to configure gyroscope range (error code: %d)\n", status);
        return false;
    }

    sensorConnected = true;
    LOG_PRINTLN("[BMI270] Connected; gyroscope range +/-2000 deg/s");
    calibrateGyro();
    if (!configureMotionInterrupt()) {
        sensorConnected = false;
        return false;
    }
    LOG_PRINTLN("[BMI270] Calibration & interrupt setup done.\n========================================\n");
    return true;
}

bool Bmi270Sensor::update() {
    if (!sensorConnected) return false;

    if (measuringDataReady) {
        uint8_t status = 0;
        const int8_t result = bmi.getStatus(&status);
        if (result != BMI2_OK) {
            if (dataReadyStats.errors == 0) dataReadyStats.firstError = result;
            ++dataReadyStats.errors;
        } else if (status & BMI2_DRDY_GYR) {
            ++dataReadyStats.ready;
        } else {
            ++dataReadyStats.notReady;
        }
    }

    if (bmi.getSensorData() != BMI2_OK) return false;
    currentSample.gyroscope = {
        static_cast<float>((bmi.data.gyroX * DEG_TO_RAD - biasX) * RAD_TO_DEG),
        static_cast<float>((bmi.data.gyroY * DEG_TO_RAD - biasY) * RAD_TO_DEG),
        static_cast<float>((bmi.data.gyroZ * DEG_TO_RAD - biasZ) * RAD_TO_DEG)};
    currentSample.acceleration = {bmi.data.accelX, bmi.data.accelY, bmi.data.accelZ};
    currentSample.timestampMs = millis();
    return true;
}

bool Bmi270Sensor::read(MotionSample& sample) {
    if (!update()) return false;
    sample = currentSample;
    return true;
}

bool Bmi270Sensor::connected() const {
    return sensorConnected;
}

void Bmi270Sensor::beginDataReadyMeasurement() {
    dataReadyStats = {};
    measuringDataReady = true;
}

Bmi270DataReadyStats Bmi270Sensor::endDataReadyMeasurement() {
    measuringDataReady = false;
    return dataReadyStats;
}

void Bmi270Sensor::enableDataReadyInterrupt(bool enable) {
    if (!sensorConnected) return;

    if (enable) {
        bmi.mapInterruptToPin(BMI2_DRDY_INT, BMI2_INT1);
        LOG_PRINTLN("[BMI270] INT1 set to continuous DATA READY interrupt (100-200 Hz)");
    } else {
        bmi.mapInterruptToPin(BMI2_ANY_MOTION_INT, BMI2_INT1);
        LOG_PRINTLN("[BMI270] INT1 set to ANY MOTION interrupt (movement/tap trigger)");
    }
}

void Bmi270Sensor::calibrateGyro() {
    LOG_PRINTLN("[BMI270] Calibrating gyro... keep device still");

    constexpr int SAMPLE_COUNT = 200;
    float sumX = 0.0f;
    float sumY = 0.0f;
    float sumZ = 0.0f;

    for (int i = 0; i < SAMPLE_COUNT; i++) {
        bmi.getSensorData();
        sumX += bmi.data.gyroX * DEG_TO_RAD;
        sumY += bmi.data.gyroY * DEG_TO_RAD;
        sumZ += bmi.data.gyroZ * DEG_TO_RAD;
        delay(5);
    }

    biasX = sumX / SAMPLE_COUNT;
    biasY = sumY / SAMPLE_COUNT;
    biasZ = sumZ / SAMPLE_COUNT;
}

bool Bmi270Sensor::configureMotionInterrupt() {
    bmi2_int_pin_config pinConfig;
    memset(&pinConfig, 0, sizeof(pinConfig));
    pinConfig.pin_type = BMI2_INT1;
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    pinConfig.int_latch = BMI2_INT_LATCH;
#else
    pinConfig.int_latch = BMI2_INT_NON_LATCH;
#endif
    pinConfig.pin_cfg[0].lvl = BMI2_INT_ACTIVE_HIGH;
    pinConfig.pin_cfg[0].od = BMI2_INT_PUSH_PULL;
    pinConfig.pin_cfg[0].output_en = BMI2_INT_OUTPUT_ENABLE;
    pinConfig.pin_cfg[0].input_en = BMI2_INT_INPUT_DISABLE;

    const int8_t pinError = bmi.setInterruptPinConfig(pinConfig);
    const int8_t anyMotionError = bmi.enableFeature(BMI2_ANY_MOTION);
    const int8_t anyMotionMapError = bmi.mapInterruptToPin(BMI2_ANY_MOTION_INT, BMI2_INT1);
    const int8_t significantMotionError = bmi.enableFeature(BMI2_SIG_MOTION);
    const int8_t significantMotionMapError =
        bmi.mapInterruptToPin(BMI2_SIG_MOTION_INT, BMI2_INT1);
    LOG_PRINTF("[BMI270] INT1 Any-Motion: %d/%d, Significant-Motion: %d/%d, Pin: %d\n",
               anyMotionError, anyMotionMapError, significantMotionError,
               significantMotionMapError, pinError);
    return pinError == BMI2_OK && anyMotionError == BMI2_OK &&
           anyMotionMapError == BMI2_OK && significantMotionError == BMI2_OK &&
           significantMotionMapError == BMI2_OK;
}

bool Bmi270Sensor::clearMotionInterrupt() {
    uint16_t status = 0;
    const int8_t result = bmi.getInterruptStatus(&status);
    if (result != BMI2_OK) {
        LOG_PRINTF("[BMI270 ERROR] Cannot clear INT1 (error code: %d)\n", result);
        return false;
    }
    return true;
}

bool Bmi270Sensor::prepareForDeepSleep() {
    if (!sensorConnected) return false;
    if (sleepConfigurationActive && !restoreAfterFailedDeepSleep()) return false;

    sleepAccelConfig = {};
    sleepAccelConfig.type = BMI2_ACCEL;
    int8_t result = bmi.getConfig(&sleepAccelConfig);
    if (result != BMI2_OK) {
        LOG_PRINTF("[BMI270 ERROR] Cannot read accelerometer config for sleep (error code: %d)\n",
                   result);
        return false;
    }

    sleepConfigurationActive = true;
    result = bmi.setAccelPowerMode(BMI2_POWER_OPT_MODE);
    if (result == BMI2_OK) result = bmi.setAccelODR(BMI2_ACC_ODR_25HZ);
    if (result == BMI2_OK) result = bmi.disableFeature(BMI2_GYRO);
    if (result == BMI2_OK) result = bmi.enableAdvancedPowerSave();
    if (result != BMI2_OK) {
        LOG_PRINTF("[BMI270 ERROR] Cannot configure low-power wake mode (error code: %d)\n",
                   result);
        restoreAfterFailedDeepSleep();
        return false;
    }

    LOG_PRINTLN("[BMI270] Deep-sleep wake mode: accelerometer power-optimized at 25 Hz; gyro off");
    return true;
}

bool Bmi270Sensor::restoreAfterFailedDeepSleep() {
    if (!sleepConfigurationActive) return true;

    bool restored = true;
    int8_t result = bmi.disableAdvancedPowerSave();
    if (result != BMI2_OK) {
        LOG_PRINTF("[BMI270 ERROR] Cannot disable advanced power save (error code: %d)\n",
                   result);
        restored = false;
    }
    result = bmi.setConfig(sleepAccelConfig);
    if (result != BMI2_OK) {
        LOG_PRINTF("[BMI270 ERROR] Cannot restore accelerometer config (error code: %d)\n",
                   result);
        restored = false;
    }
    result = bmi.enableFeature(BMI2_GYRO);
    if (result != BMI2_OK) {
        LOG_PRINTF("[BMI270 ERROR] Cannot re-enable gyroscope (error code: %d)\n", result);
        restored = false;
    }
    if (restored) sleepConfigurationActive = false;
    return restored;
}
