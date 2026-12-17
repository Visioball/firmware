#pragma once
#include <Arduino.h>
#include "../configuration/RuntimeConfiguration.h"
#include "CommunicationProtocol.h"

enum class BleLinkState { Disconnected, Connected, Lost };

struct BleMeasurement {
    bool connectedAtStart = false;
    bool connectedAtEnd = false;
    uint32_t connections = 0;
    uint32_t disconnections = 0;
    uint32_t unexpectedLosses = 0;
};

void bleInit(const char* deviceName, const CommunicationProtocol::DeviceStatus& initialStatus = {});
void bleManagerInit(const char* deviceName);
bool bleClientConnected();
BleLinkState bleLinkState();
void beginBleMeasurement();
BleMeasurement endBleMeasurement();
bool receiveConfiguration(ConfigurationUpdate& update);
void publishDeviceStatus(const CommunicationProtocol::DeviceStatus& status);
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
void publishOtaStatus(bool active);
#endif
bool publishAudioCatalog(const CommunicationProtocol::AudioMode* modes, size_t count);

void sendBattery(uint8_t percent);
void SendCharging(bool charging);

bool IsPlayingBLE();
float GetReceivedVolume();

class Sound;
class Light;
class Energy;

class BleController {
public:
    BleController(Sound& sound, Light& light, Energy& energy)
        : sound_(sound), light_(light), energy_(energy) {}

    bool begin(bool chargingAvailable, bool charging);
    void applyConfiguration();
    void updateConnection(uint32_t now);
    CommunicationProtocol::DeviceStatus deviceStatus(bool chargingAvailable, bool charging);

private:
    Sound& sound_;
    Light& light_;
    Energy& energy_;
};