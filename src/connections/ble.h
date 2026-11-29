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
bool publishAudioCatalog(const CommunicationProtocol::AudioMode* modes, size_t count);

void sendBattery(uint8_t percent);
void SendCharging(bool charging);

bool IsPlayingBLE();
float GetReceivedVolume();