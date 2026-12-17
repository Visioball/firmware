#include <cassert>

#include "Arduino.h"
#include "ArduinoOTA.h"
#include "WiFi.h"
#include "connections/OtaAccessPoint.h"

uint32_t fakeMillis = 10000;
int fakeCharger = 0;
FakeSerial Serial;
FakeArduinoOta ArduinoOTA;
FakeWiFi WiFi;

int main() {
    OtaAccessPoint::begin();
    OtaAccessPoint::update();
    assert(!OtaAccessPoint::active());

    OtaAccessPoint::setEnabled(true);
    OtaAccessPoint::update();
    assert(OtaAccessPoint::active());
    fakeMillis += 120000;
    OtaAccessPoint::update();
    assert(OtaAccessPoint::active());

    OtaAccessPoint::setEnabled(false);
    OtaAccessPoint::update();
    assert(!OtaAccessPoint::active());

    WiFi.startSucceeds = false;
    OtaAccessPoint::setEnabled(true);
    OtaAccessPoint::update();
    assert(!OtaAccessPoint::active());
    WiFi.startSucceeds = true;
    fakeMillis += 6000;
    OtaAccessPoint::update();
    assert(!OtaAccessPoint::active());

    fakeCharger = HIGH;
    OtaAccessPoint::begin();
    fakeMillis += 100;
    OtaAccessPoint::update();
    fakeMillis += 100;
    OtaAccessPoint::update();
    assert(OtaAccessPoint::active());
    OtaAccessPoint::setEnabled(false);
    OtaAccessPoint::update();
    assert(!OtaAccessPoint::active());
    fakeMillis += 10000;
    OtaAccessPoint::update();
    assert(!OtaAccessPoint::active());
}
