#include <cassert>
#include "Arduino.h"
#include "WiFi.h"
#include "connections/OtaAccessPoint.h"

void advance(uint32_t ms) {
  testTimeMs += ms;
  OtaAccessPoint::update();
}

void setCharger(bool present) {
  testChargerPresent = present;
  for (int i = 0; i < 3; ++i) advance(100);
}

int main() {
  OtaAccessPoint::begin();
  advance(5000);
  assert(!OtaAccessPoint::active());

  OtaAccessPoint::setEnabled(true);
  advance(0);
  assert(OtaAccessPoint::active());
  const int attempts = WiFi.startAttempts;
  OtaAccessPoint::setEnabled(true);
  advance(100);
  assert(WiFi.startAttempts == attempts);
  OtaAccessPoint::setEnabled(false);
  advance(0);
  assert(!OtaAccessPoint::active());
  assert(WiFi.currentMode == WIFI_OFF);

  setCharger(true);
  advance(5000);
  assert(OtaAccessPoint::active());
  OtaAccessPoint::setEnabled(false);
  advance(0);
  assert(OtaAccessPoint::active());
  setCharger(false);
  advance(59999);
  assert(OtaAccessPoint::active());
  advance(1);
  assert(!OtaAccessPoint::active());

  setCharger(true);
  advance(5000);
  OtaAccessPoint::setEnabled(true);
  setCharger(false);
  advance(60000);
  assert(OtaAccessPoint::active());
  OtaAccessPoint::setEnabled(false);
  advance(0);
  assert(!OtaAccessPoint::active());

  setCharger(true);
  advance(5000);
  OtaAccessPoint::setEnabled(true);
  setCharger(false);
  OtaAccessPoint::setEnabled(false);
  advance(0);
  assert(OtaAccessPoint::active());
  advance(60000);
  assert(!OtaAccessPoint::active());

  WiFi.startSucceeds = false;
  OtaAccessPoint::setEnabled(true);
  advance(0);
  assert(!OtaAccessPoint::active());
  const int failedAttempts = WiFi.startAttempts;
  WiFi.startSucceeds = true;
  advance(4999);
  assert(WiFi.startAttempts == failedAttempts);
  advance(1);
  assert(OtaAccessPoint::active());
}
