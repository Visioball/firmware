#pragma once
#include <string>

struct IPAddress {
  IPAddress(int, int, int, int) {}
  std::string toString() const { return "192.168.4.1"; }
};
inline constexpr int WIFI_AP = 1;
inline constexpr int WIFI_OFF = 0;

struct TestWiFi {
  int currentMode = WIFI_OFF;
  int startAttempts = 0;
  bool startSucceeds = true;
  void persistent(bool) {}
  void mode(int value) { currentMode = value; }
  void setSleep(bool) {}
  bool softAPConfig(IPAddress, IPAddress, IPAddress) { return true; }
  bool softAP(const char*) { ++startAttempts; return startSucceeds; }
  void softAPdisconnect(bool) {}
  IPAddress softAPIP() const { return IPAddress(192, 168, 4, 1); }
};
inline TestWiFi WiFi;
