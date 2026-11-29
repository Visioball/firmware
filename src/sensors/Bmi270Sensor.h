#pragma once
#include <Arduino.h>
#include <SparkFun_BMI270_Arduino_Library.h>
#include "interfaces/IMotionInterrupt.h"
#include "interfaces/IMotionSensor.h"

struct Bmi270AudioSample {
    float angularSpeed = 0.0f;
    float angularVelocityZ = 0.0f;
    float roll = 0.0f;
    float pitch = 0.0f;
    float gyroX = 0.0f;
    float gyroY = 0.0f;
    float gyroZ = 0.0f;
    float accelX = 0.0f;
    float accelY = 0.0f;
    float accelZ = 0.0f;
};

struct Bmi270DataReadyStats {
    uint32_t ready = 0;
    uint32_t notReady = 0;
    uint32_t errors = 0;
    int8_t firstError = 0;
};

class Bmi270Sensor : public IMotionSensor, public IMotionInterrupt {
public:
    bool begin() override;
    bool read(MotionSample& sample) override;
    bool connected() const;
    const Bmi270AudioSample& audioSample() const;
    void beginDataReadyMeasurement();
    Bmi270DataReadyStats endDataReadyMeasurement();
    void enableDataReadyInterrupt(bool enable);
    bool clearMotionInterrupt() override;

private:
    bool update();
    void calibrateGyro();
    void captureReferenceOrientation();
    bool configureMotionInterrupt();

    BMI270 bmi;
    Bmi270AudioSample currentSample;
    bool sensorConnected = false;
    bool measuringDataReady = false;
    Bmi270DataReadyStats dataReadyStats;
    float biasX = 0.0f;
    float biasY = 0.0f;
    float biasZ = 0.0f;
    float smoothGyro = 0.0f;
    float smoothRoll = 0.0f;
    float smoothPitch = 0.0f;
    float rollReference = 0.0f;
    float pitchReference = 0.0f;
};