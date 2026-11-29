#include <cassert>
#include "SerialLogging.h"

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
}
