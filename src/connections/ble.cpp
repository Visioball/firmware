#include "ble.h"
#include "debug/SerialLogging.h"
#include "../light/Light.h"
#include "../sound/Sound.h"
#include "../energy/Energy.h"
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
#include "OtaAccessPoint.h"
#endif
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <ArduinoJson.h>

static BLEServer *bleServer = nullptr;
static BLECharacteristic *mainChar = nullptr;
static BLECharacteristic *batChar = nullptr;
static BLECharacteristic *statusChar = nullptr;
static BLECharacteristic *audioCatalogChar = nullptr;
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
static BLECharacteristic *otaStatusChar = nullptr;
#endif
static std::array<uint8_t, 6> lastStatus{};
static float receivedVolume = 5.0f;

namespace
{
    constexpr size_t MAX_CONFIGURATION_BYTES = 1024;
    constexpr uint32_t CONFIGURATION_TIMEOUT_MS = 5000;
    constexpr uint32_t MANUAL_DISCONNECT_WINDOW_MS = 15000;
    QueueHandle_t configurationQueue = nullptr;
    String configurationBuffer;
    uint32_t lastConfigurationChunkAt = 0;
    ConfigurationParser configurationParser;
    portMUX_TYPE linkMux = portMUX_INITIALIZER_UNLOCKED;
    BleLinkState linkState = BleLinkState::Disconnected;
    bool manualDisconnectRequested = false;
    uint32_t manualDisconnectRequestedAt = 0;
    bool measuringBle = false;
    BleMeasurement bleMeasurement;

    bool queueConfiguration(const ConfigurationUpdate &update)
    {
        if (!configurationQueue || xQueueSend(configurationQueue, &update, 0) != pdTRUE)
        {
            LOG_PRINTLN("[BLE] Configuration queue full or unavailable");
            return false;
        }
        if (update.hasVolume)
            receivedVolume = update.volume;
        return true;
    }

    void receiveConfigurationChunk(const String &chunk)
    {
        if (configurationBuffer.length() + chunk.length() > MAX_CONFIGURATION_BYTES)
        {
            configurationBuffer = "";
            LOG_PRINTLN("[BLE] Configuration exceeds 1024 bytes");
            return;
        }
        configurationBuffer += chunk;
        lastConfigurationChunkAt = millis();

        ConfigurationUpdate update;
        const auto result = configurationParser.parse(configurationBuffer.c_str(),
                                                      configurationBuffer.length(), update);
        if (result == ConfigurationParseResult::Incomplete)
            return;
        configurationBuffer = "";
        if (result == ConfigurationParseResult::Invalid)
        {
            LOG_PRINTLN("[BLE] Invalid configuration");
            return;
        }
        if (queueConfiguration(update))
        {
            LOG_PRINTLN("[BLE] Configuration received");
        }
    }
}

std::atomic<bool> isPlayingBLE{false};

bool IsPlayingBLE()
{
    return isPlayingBLE.load();
}

float GetReceivedVolume()
{
    return receivedVolume;
}

bool BleController::begin(bool chargingAvailable, bool charging)
{
    bleInit("Visioball", deviceStatus(chargingAvailable, charging));
    CommunicationProtocol::AudioMode modes[CommunicationProtocol::MAX_AUDIO_MODES];
    const int count = sound_.getEffectCount();
    if (count > static_cast<int>(CommunicationProtocol::MAX_AUDIO_MODES))
    {
        LOG_PRINTLN("[SYSTEM] Too many audio modes for BLE catalog");
        return false;
    }
    for (int i = 0; i < count; ++i)
    {
        const SoundEffectType type = sound_.getEffectType(i);
        modes[i] = {static_cast<uint8_t>(i), sound_.getEffectName(i),
                    type == SoundEffectType::SoundFont ? "sf2" : type == SoundEffectType::WAV ? "wav"
                                                                                              : "synth"};
    }
    if (!publishAudioCatalog(modes, count))
    {
        LOG_PRINTLN("[SYSTEM] Cannot publish audio catalog; tasks were not started");
        return false;
    }
    return true;
}

void BleController::applyConfiguration()
{
    ConfigurationUpdate ConfigUpdate;
    while (receiveConfiguration(ConfigUpdate))
    {
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
        if (ConfigUpdate.hasOtaEnabled)
            OtaAccessPoint::setEnabled(ConfigUpdate.otaEnabled);
#else
        if (ConfigUpdate.hasOtaEnabled)
            LOG_PRINTLN("[BLE] OTA control is unavailable on this board");
#endif
        if (ConfigUpdate.hasAudioMode && !sound_.selectEffectIndex(ConfigUpdate.audioModeIndex))
        {
            LOG_PRINTF("[BLE] Audio mode index %d is invalid or could not be loaded\n", ConfigUpdate.audioModeIndex);
        }
        if (ConfigUpdate.hasVolume)
            sound_.setMasterVolume(ConfigUpdate.volume);

        LightSettings settings = light_.getSettings();
        if (ConfigUpdate.hasLightStatus)
            settings.enabled = ConfigUpdate.lightSettings.enabled;
        if (ConfigUpdate.hasLightIntensity)
            settings.intensity = ConfigUpdate.lightSettings.intensity;
        if (ConfigUpdate.hasLightEffect)
            settings.effect = ConfigUpdate.lightSettings.effect;
        if (ConfigUpdate.hasLightColor)
        {
            settings.red = ConfigUpdate.lightSettings.red;
            settings.green = ConfigUpdate.lightSettings.green;
            settings.blue = ConfigUpdate.lightSettings.blue;
        }
        if (ConfigUpdate.hasLightStatus || ConfigUpdate.hasLightIntensity || ConfigUpdate.hasLightColor ||
            ConfigUpdate.hasLightEffect)
        {
            if (!light_.setSettings(settings))
            {
                LOG_PRINTLN("[BLE] Invalid light effect");
                continue;
            }
            light_.applyConnectionState(bleLinkState() != BleLinkState::Disconnected);
        }
    }
}

void BleController::updateConnection(uint32_t now)
{
    const BleLinkState link = bleLinkState();
    if (energy_.updateBleConnection(link == BleLinkState::Connected,
                                    link == BleLinkState::Lost, now))
    {
        light_.applyConnectionState(link != BleLinkState::Disconnected);
    }
}

CommunicationProtocol::DeviceStatus BleController::deviceStatus(bool chargingAvailable, bool charging)
{
    CommunicationProtocol::DeviceStatus status;
    status.lightEnabled = light_.getSettings().enabled;
    status.lightIntensity = light_.getSettings().intensity;
    status.audioPlaying = IsPlayingBLE();
    status.audioVolume = static_cast<uint8_t>(std::round(sound_.getMasterVolume()));
    status.batteryAvailable = energy_.getCachedBatteryLevel(status.batteryLevel, millis());
    status.chargingAvailable = chargingAvailable;
    status.charging = chargingAvailable && charging;
    const int selectedMode = sound_.getEffectIndex();
    status.audioModeIndex = selectedMode >= 0 ? static_cast<uint8_t>(selectedMode)
                                              : CommunicationProtocol::NO_AUDIO_MODE;
    return status;
}

bool receiveConfiguration(ConfigurationUpdate &update)
{
    return configurationQueue && xQueueReceive(configurationQueue, &update, 0) == pdTRUE;
}

void sendBattery(uint8_t percent)
{
    if (!batChar)
        return;

    char buffer[16];
    snprintf(buffer, sizeof(buffer), "BAT%%:%u", percent);
    batChar->setValue((uint8_t *)buffer, strlen(buffer));
    batChar->notify();
}

void SendCharging(bool charging)
{
    if (!batChar)
        return;

    char buffer[20];
    snprintf(buffer, sizeof(buffer), "CHARGING:%s", charging ? "TRUE" : "FALSE");
    batChar->setValue((uint8_t *)buffer, strlen(buffer));
    batChar->notify();
}

class ServerCallbacks : public BLEServerCallbacks
{
    void onConnect(BLEServer *server) override
    {
        portENTER_CRITICAL(&linkMux);
        linkState = BleLinkState::Connected;
        manualDisconnectRequested = false;
        if (measuringBle)
            ++bleMeasurement.connections;
        portEXIT_CRITICAL(&linkMux);
        LOG_PRINTLN("[BLE] Client connected");
    }

    void onDisconnect(BLEServer *server) override
    {
        const uint32_t now = millis();
#if defined(CONFIG_BLUEDROID_ENABLED)
        const bool anotherClientConnected = server->getConnectedCount() > 1;
#else
        const bool anotherClientConnected = server->getConnectedCount() > 0;
#endif
        portENTER_CRITICAL(&linkMux);
        const bool manual = manualDisconnectRequested &&
                            static_cast<uint32_t>(now - manualDisconnectRequestedAt) <= MANUAL_DISCONNECT_WINDOW_MS;
        manualDisconnectRequested = false;
        linkState = anotherClientConnected ? BleLinkState::Connected : manual ? BleLinkState::Disconnected
                                                                              : BleLinkState::Lost;
        if (measuringBle)
        {
            ++bleMeasurement.disconnections;
            if (!manual && !anotherClientConnected)
                ++bleMeasurement.unexpectedLosses;
        }
        portEXIT_CRITICAL(&linkMux);
        if (manual && !anotherClientConnected)
            isPlayingBLE.store(false);
        configurationBuffer = "";
        LOG_PRINTF("[BLE] Client disconnected (%s)\n", manual ? "manual" : "unexpected");
        delay(100);
        server->getAdvertising()->start();
        LOG_PRINTLN("[BLE] Advertising restarted");
    }
};

class CharCallbacks : public BLECharacteristicCallbacks
{
    void onWrite(BLECharacteristic *characteristic) override
    {
        String value = characteristic->getValue();

        if (configurationBuffer.length() &&
            millis() - lastConfigurationChunkAt > CONFIGURATION_TIMEOUT_MS)
        {
            configurationBuffer = "";
            LOG_PRINTLN("[BLE] Incomplete configuration timed out");
        }
        if (configurationBuffer.length())
        {
            receiveConfigurationChunk(value);
            return;
        }
        size_t firstCharacter = 0;
        while (firstCharacter < value.length() &&
               std::isspace(static_cast<unsigned char>(value[firstCharacter])))
        {
            ++firstCharacter;
        }
        if (firstCharacter < value.length() && value[firstCharacter] == '{')
        {
            receiveConfigurationChunk(value);
            return;
        }
        value.trim();

        if (value.startsWith("MODE:"))
        {
            const char *number = value.c_str() + 5;
            char *end = nullptr;
            long modeIndex = std::strtol(number, &end, 10);
            if (end == number || *end != '\0' || modeIndex < 0 ||
                modeIndex >= static_cast<long>(CommunicationProtocol::MAX_AUDIO_MODES))
            {
                LOG_PRINTLN("[BLE] Invalid audio mode");
                return;
            }
            ConfigurationUpdate update;
            update.hasAudioMode = true;
            update.audioModeIndex = static_cast<int>(modeIndex);
            queueConfiguration(update);
        }
        else if (value.startsWith("VOL:"))
        {
            const char *number = value.c_str() + 4;
            char *end = nullptr;
            ConfigurationUpdate update;
            update.volume = std::strtof(number, &end);
            if (end == number || *end != '\0' || !std::isfinite(update.volume) ||
                update.volume < 0.0f || update.volume > 100.0f)
            {
                LOG_PRINTLN("[BLE] Invalid volume");
                return;
            }
            update.hasVolume = true;
            queueConfiguration(update);
        }
        else if (value == "DISCONNECT")
        {
            const uint32_t now = millis();
            portENTER_CRITICAL(&linkMux);
            manualDisconnectRequested = true;
            manualDisconnectRequestedAt = now;
            portEXIT_CRITICAL(&linkMux);
            LOG_PRINTLN("[CMD] Manual disconnect requested");
        }
        else if (value == "CANCEL_DISCONNECT")
        {
            portENTER_CRITICAL(&linkMux);
            manualDisconnectRequested = false;
            portEXIT_CRITICAL(&linkMux);
            LOG_PRINTLN("[CMD] Manual disconnect cancelled");
        }
        else if (value == "PING" || value == "PING_STOP")
        {
            return;
        }
        else if (value == "PAUSE")
        {
            if (!isPlayingBLE.exchange(false))
                return;
            LOG_PRINTLN("[CMD] PAUSE -> paused");
        }
        else if (value == "PLAY")
        {
            if (isPlayingBLE.exchange(true))
                return;
            LOG_PRINTLN("[CMD] PLAY -> playing");
        }
        else
        {
            LOG_PRINTF("[CMD] Unknown: %s\n", value.c_str());
        }
    }
};

void publishDeviceStatus(const CommunicationProtocol::DeviceStatus &status)
{
    if (!statusChar)
        return;
    const auto encoded = CommunicationProtocol::encode(status);
    if (encoded == lastStatus)
        return;
    lastStatus = encoded;
    statusChar->setValue(lastStatus.data(), lastStatus.size());
    if (bleClientConnected())
        statusChar->notify();
}

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
void publishOtaStatus(bool active)
{
    if (!otaStatusChar) return;
    static int lastValue = -1;
    const uint8_t value = active ? 1 : 0;
    if (lastValue == value) return;
    lastValue = value;
    otaStatusChar->setValue(&value, sizeof(value));
}
#endif

bool publishAudioCatalog(const CommunicationProtocol::AudioMode *modes, size_t count)
{
    if (!audioCatalogChar || !modes || count > CommunicationProtocol::MAX_AUDIO_MODES)
    {
        LOG_PRINTLN("[BLE] Audio catalog unavailable or too large");
        return false;
    }
    JsonDocument document;
    document["version"] = CommunicationProtocol::AUDIO_CATALOG_VERSION;
    JsonArray list = document["modes"].to<JsonArray>();
    for (size_t i = 0; i < count; ++i)
    {
        JsonObject entry = list.add<JsonObject>();
        entry["index"] = modes[i].index;
        entry["name"] = modes[i].name;
        entry["type"] = modes[i].type;
    }
    if (measureJson(document) > CommunicationProtocol::MAX_AUDIO_CATALOG_BYTES)
    {
        LOG_PRINTLN("[BLE] Audio catalog exceeds 512 bytes");
        return false;
    }
    String json;
    serializeJson(document, json);
    audioCatalogChar->setValue(json);
    return true;
}

void bleInit(const char *name, const CommunicationProtocol::DeviceStatus &initialStatus)
{
    configurationQueue = xQueueCreate(8, sizeof(ConfigurationUpdate));
    if (!configurationQueue)
    {
        LOG_PRINTLN("[BLE] Cannot allocate configuration queue");
        return;
    }
    configurationBuffer.reserve(MAX_CONFIGURATION_BYTES);
    BLEDevice::init(name);
    BLEDevice::setMTU(517);
    BLEDevice::setPower(ESP_PWR_LVL_P9);

    bleServer = BLEDevice::createServer();
    bleServer->setCallbacks(new ServerCallbacks());

    BLEService *service = bleServer->createService(CommunicationProtocol::SERVICE_UUID);
    mainChar = service->createCharacteristic(
        CommunicationProtocol::COMMAND_UUID,
        BLECharacteristic::PROPERTY_WRITE);
    batChar = service->createCharacteristic(
        CommunicationProtocol::BATTERY_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    statusChar = service->createCharacteristic(
        CommunicationProtocol::STATUS_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    audioCatalogChar = service->createCharacteristic(
        CommunicationProtocol::AUDIO_CATALOG_UUID,
        BLECharacteristic::PROPERTY_READ);
#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
    otaStatusChar = service->createCharacteristic(
        CommunicationProtocol::OTA_STATUS_UUID,
        BLECharacteristic::PROPERTY_READ);
    publishOtaStatus(OtaAccessPoint::active());
#endif
    publishDeviceStatus(initialStatus);

    mainChar->setCallbacks(new CharCallbacks());
    mainChar->setValue("ACTIVE");
    service->start();

    BLEAdvertising *advertising = bleServer->getAdvertising();
    BLEAdvertisementData advertisementData;
    advertisementData.setFlags(0x06);
    advertisementData.setCompleteServices(BLEUUID(CommunicationProtocol::SERVICE_UUID));
    advertising->setAdvertisementData(advertisementData);

    BLEAdvertisementData scanResponseData;
    scanResponseData.setName(String(name));
    advertising->setScanResponseData(scanResponseData);
    advertising->setScanResponse(true);
    advertising->setMinPreferred(0x06);
    advertising->setMinPreferred(0x12);
    advertising->start();

    LOG_PRINTF("[BLE] Advertising as '%s' with service %s\n", name, CommunicationProtocol::SERVICE_UUID);
}

void bleManagerInit(const char *deviceName)
{
    bleInit(deviceName);
}

bool bleClientConnected()
{
    return bleServer && bleServer->getConnectedCount() > 0;
}

BleLinkState bleLinkState()
{
    portENTER_CRITICAL(&linkMux);
    const BleLinkState state = linkState;
    portEXIT_CRITICAL(&linkMux);
    return state;
}

void beginBleMeasurement()
{
    portENTER_CRITICAL(&linkMux);
    bleMeasurement = {};
    bleMeasurement.connectedAtStart = linkState == BleLinkState::Connected;
    measuringBle = true;
    portEXIT_CRITICAL(&linkMux);
}

BleMeasurement endBleMeasurement()
{
    portENTER_CRITICAL(&linkMux);
    measuringBle = false;
    bleMeasurement.connectedAtEnd = linkState == BleLinkState::Connected;
    const BleMeasurement result = bleMeasurement;
    portEXIT_CRITICAL(&linkMux);
    return result;
}