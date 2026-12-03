#include <cassert>
#include "debug/SerialLogging.h"
#include "debug/DebugLogger.h"
#include "motion/Motion.h"

class FakeMotionSensor : public IMotionSensor {
public:
    bool begin() override { return true; }
    bool read(MotionSample& sample) override {
        sample.acceleration = {0.0f, 0.0f, 1.0f};
        sample.gyroscope = {1.0f, 2.0f, 3.0f};
        return true;
    }
    bool clearMotionInterrupt() override { return false; }
};

int main() {
    assert(SerialLogging::enabled());
    LOG_PRINTLN("startup");
    assert(Serial.output == "startup\n");

    SerialLogging::finishStartup();
    assert(!SerialLogging::enabled());
    assert(Serial.flushCount == 1);
    Serial.output.clear();
    int calls = 0;
    LOG_PRINT((++calls, "hidden"));
    LOG_PRINTF("%d", ++calls);
    LOG_FLUSH();
    assert(calls == 0 && Serial.flushCount == 1 && Serial.output.empty());

    assert(!SerialLogging::handleCommand('x'));
    assert(SerialLogging::handleCommand('L'));
    assert(SerialLogging::enabled());
    LOG_PRINT("visible");
    LOG_FLUSH();
    assert(Serial.flushCount == 2);
    assert(Serial.output == "[CMD] Serial logging: ON\nvisible");

    assert(SerialLogging::handleCommand('l'));
    assert(!SerialLogging::enabled());
    LOG_PRINTLN("hidden");
    assert(Serial.output == "[CMD] Serial logging: ON\nvisible[CMD] Serial logging: OFF\n");

    SerialLogging::setEnabled(true);
    Serial.output.clear();
    FakeMotionSensor sensor;
    Orientation orientation;
    Motion motion(sensor, orientation);
    DebugLogger::printMotion(motion, orientation);
    assert(Serial.output.find("Accel direction unavailable") != std::string::npos);
    assert(Serial.output.find("Orientation unavailable") != std::string::npos);
    assert(motion.begin() && motion.update());
    Serial.output.clear();
    DebugLogger::printMotion(motion, orientation);
    assert(Serial.output.find("Gyro (deg/s): X  1.00 Y  2.00 Z  3.00") != std::string::npos);
    assert(Serial.output.find("Orientation (w,x,y,z):") != std::string::npos);
}
