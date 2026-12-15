#pragma once

using ota_error_t = int;
inline constexpr int U_SPIFFS = 100;

struct TestArduinoOTA {
  void setHostname(const char*) {}
  void setMdnsEnabled(bool) {}
  template <typename Callback> void onStart(Callback) {}
  template <typename Callback> void onEnd(Callback) {}
  template <typename Callback> void onError(Callback) {}
  int getCommand() const { return 0; }
  void begin() {}
  void end() {}
  void handle() {}
};
inline TestArduinoOTA ArduinoOTA;
