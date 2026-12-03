#include <cassert>

#include "motion/sensors/Bmi270Sensor.h"

int main() {
    Bmi270Sensor sensor;
    MotionSample sample;
    assert(sensor.begin());
    assert(sensor.read(sample));
    assert(fakeStatusCalls == 0);

    sensor.beginDataReadyMeasurement();
    fakeStatus = BMI2_DRDY_GYR;
    assert(sensor.read(sample));
    fakeStatus = 0;
    assert(sensor.read(sample));
    fakeStatusResult = -7;
    assert(sensor.read(sample));
    const Bmi270DataReadyStats stats = sensor.endDataReadyMeasurement();
    assert(stats.ready == 1 && stats.notReady == 1 && stats.errors == 1);
    assert(stats.firstError == -7 && fakeStatusCalls == 3);

    assert(sensor.read(sample));
    assert(fakeStatusCalls == 3);
    sensor.beginDataReadyMeasurement();
    fakeStatusResult = BMI2_OK;
    fakeStatus = BMI2_DRDY_GYR;
    fakeReadResult = -3;
    assert(!sensor.read(sample));
    const Bmi270DataReadyStats next = sensor.endDataReadyMeasurement();
    assert(next.ready == 1 && next.notReady == 0 && next.errors == 0);
}
