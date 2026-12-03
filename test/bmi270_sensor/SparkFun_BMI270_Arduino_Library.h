#pragma once

#include <cstdint>
#include "SPI.h"

constexpr int BMI2_OK = 0;
constexpr uint8_t BMI2_DRDY_GYR = 0x40;
constexpr int BMI2_GYRO = 1;
constexpr int BMI2_GYR_RANGE_2000 = 2;
constexpr int BMI2_INT1 = 1;
constexpr int BMI2_DRDY_INT = 2;
constexpr int BMI2_ANY_MOTION = 3;
constexpr int BMI2_ANY_MOTION_INT = 4;
constexpr int BMI2_INT_LATCH = 1;
constexpr int BMI2_INT_NON_LATCH = 0;
constexpr int BMI2_INT_ACTIVE_HIGH = 1;
constexpr int BMI2_INT_PUSH_PULL = 0;
constexpr int BMI2_INT_OUTPUT_ENABLE = 1;
constexpr int BMI2_INT_INPUT_DISABLE = 0;

struct bmi2_sens_config {
    int type = 0;
    struct { struct { int range = BMI2_GYR_RANGE_2000; } gyr; } cfg;
};
struct bmi2_int_pin_config {
    int pin_type;
    int int_latch;
    struct { int lvl; int od; int output_en; int input_en; } pin_cfg[2];
};
inline uint8_t fakeStatus = 0;
inline int8_t fakeStatusResult = BMI2_OK;
inline int8_t fakeReadResult = BMI2_OK;
inline int fakeStatusCalls = 0;

class BMI270 {
public:
    struct {
        float gyroX = 0, gyroY = 0, gyroZ = 0;
        float accelX = 0, accelY = 0, accelZ = 1;
    } data;
    int8_t beginSPI(int, uint32_t, SPIClass&) { return BMI2_OK; }
    int8_t getConfig(bmi2_sens_config*) { return BMI2_OK; }
    int8_t setConfig(bmi2_sens_config) { return BMI2_OK; }
    int8_t getStatus(uint8_t* status) {
        ++fakeStatusCalls;
        *status = fakeStatus;
        return fakeStatusResult;
    }
    int8_t getSensorData() { return fakeReadResult; }
    int8_t setInterruptPinConfig(bmi2_int_pin_config) { return BMI2_OK; }
    int8_t enableFeature(int) { return BMI2_OK; }
    int8_t mapInterruptToPin(int, int) { return BMI2_OK; }
    int8_t getInterruptStatus(uint16_t*) { return BMI2_OK; }
};
