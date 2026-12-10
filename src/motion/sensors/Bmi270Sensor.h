#pragma once
#include <Arduino.h>
#include <SparkFun_BMI270_Arduino_Library.h>
#include "interfaces/IMotionSensor.h"

struct Bmi270DataReadyStats {
    uint32_t ready = 0;
    uint32_t notReady = 0;
    uint32_t errors = 0;
    int8_t firstError = 0;
};

class Bmi270Sensor : public IMotionSensor {
public:
    bool begin() override;
    bool read(MotionSample& sample) override;
    bool connected() const;
    void beginDataReadyMeasurement();
    Bmi270DataReadyStats endDataReadyMeasurement();
    void enableDataReadyInterrupt(bool enable);
    bool clearMotionInterrupt() override;
    bool prepareForDeepSleep();
    bool restoreAfterFailedDeepSleep();

private:
    bool update();
    void calibrateGyro();
    bool configureMotionInterrupt();

    BMI270 bmi;
    MotionSample currentSample;
    bool sensorConnected = false;
    bool measuringDataReady = false;
    Bmi270DataReadyStats dataReadyStats;
    float biasX = 0.0f;
    float biasY = 0.0f;
    float biasZ = 0.0f;
    bmi2_sens_config sleepAccelConfig{};
    bool sleepConfigurationActive = false;
};
