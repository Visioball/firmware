#pragma once
using ota_error_t = int;
constexpr int U_SPIFFS = 100;
struct FakeArduinoOta {
    void setHostname(const char*) {}
    void setMdnsEnabled(bool) {}
    template <typename F> void onStart(F) {}
    template <typename F> void onEnd(F) {}
    template <typename F> void onError(F) {}
    int getCommand() { return 0; }
    void begin() {}
    void end() {}
    void handle() {}
};
extern FakeArduinoOta ArduinoOTA;
