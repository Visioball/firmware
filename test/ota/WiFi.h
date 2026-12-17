#pragma once
#include <string>

constexpr int WIFI_AP = 1;
constexpr int WIFI_OFF = 0;
struct IPAddress {
    IPAddress(int, int, int, int) {}
    std::string toString() const { return "192.168.4.1"; }
};
struct FakeWiFi {
    bool startSucceeds = true;
    void persistent(bool) {}
    void mode(int) {}
    void setSleep(bool) {}
    bool softAPConfig(IPAddress, IPAddress, IPAddress) { return startSucceeds; }
    bool softAP(const char*) { return startSucceeds; }
    void softAPdisconnect(bool) {}
    IPAddress softAPIP() { return {192, 168, 4, 1}; }
};
extern FakeWiFi WiFi;
