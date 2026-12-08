#include "ble_service.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "../config/app_config.h"

static constexpr size_t MAX_GAME_BYTES = 16384;  // bescherming tegen te grote games

static BLEServer*         bleServer = nullptr;
static BLEService*        bleServiceInstance = nullptr;
static BLECharacteristic* bleStatusChar = nullptr;
static BLECharacteristic* bleCommandChar = nullptr;
static BLECharacteristic* bleGameChar = nullptr;
static bool               bleDeviceConnected = false;

// ---- Commando's (app -> bal) ----
static String lastReceivedCommand = "";
static bool   newCommandAvailable = false;

// ---- Game-ontvangst (app -> bal, in chunks) ----
static String        gameBuffer;
static size_t        gameExpectedLen = 0;
static bool          gameReceiving = false;
static GameRxStatus  gameRxStatus = GameRxStatus::None;

class ServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) override {
        bleDeviceConnected = true;
        Serial.println("[BLE] Client connected.");
    }

    void onDisconnect(BLEServer* pServer) override {
        bleDeviceConnected = false;
        gameReceiving = false;  // halve overdracht afbreken
        Serial.println("[BLE] Client disconnected. Restarting advertising...");
        BLEDevice::startAdvertising();
    }
};

class CommandCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* pCharacteristic) override {
        String value = pCharacteristic->getValue();
        if (value.length() > 0) {
            lastReceivedCommand = value;
            newCommandAvailable = true;
            Serial.printf("[BLE] Command received: %s\n", value.c_str());
        }
    }
};

// Elk bericht: eerste byte = type ('B' begin, 'D' data, 'E' einde)
class GameCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* pCharacteristic) override {
        uint8_t* data = pCharacteristic->getData();
        size_t len = pCharacteristic->getLength();
        if (data == nullptr || len < 1) return;

        const char type = (char)data[0];

        switch (type) {
            case 'B': {
                String lenStr;
                for (size_t i = 1; i < len; i++) lenStr += (char)data[i];
                gameExpectedLen = (size_t)lenStr.toInt();
                gameBuffer = "";

                if (gameExpectedLen == 0 || gameExpectedLen > MAX_GAME_BYTES) {
                    gameReceiving = false;
                    gameRxStatus = GameRxStatus::TooLarge;
                    Serial.printf("[BLE] Game rejected, size %u not allowed\n", (unsigned)gameExpectedLen);
                } else {
                    gameBuffer.reserve(gameExpectedLen);
                    gameReceiving = true;
                    gameRxStatus = GameRxStatus::None;
                    Serial.printf("[BLE] Game transfer started (%u bytes)\n", (unsigned)gameExpectedLen);
                }
                break;
            }
            case 'D': {
                if (!gameReceiving) break;
                for (size_t i = 1; i < len; i++) gameBuffer += (char)data[i];
                if (gameBuffer.length() > MAX_GAME_BYTES) {
                    gameReceiving = false;
                    gameRxStatus = GameRxStatus::TooLarge;
                }
                break;
            }
            case 'E': {
                if (!gameReceiving) break;
                gameReceiving = false;
                if (gameBuffer.length() == gameExpectedLen) {
                    gameRxStatus = GameRxStatus::Complete;
                    Serial.println("[BLE] Game transfer complete.");
                } else {
                    gameRxStatus = GameRxStatus::LengthMismatch;
                    Serial.printf("[BLE] Game length mismatch: got %u, expected %u\n",
                                  (unsigned)gameBuffer.length(), (unsigned)gameExpectedLen);
                }
                break;
            }
            default:
                break;
        }
    }
};

void initBle() {
    Serial.printf("[BLE] Initializing BLE Device: %s\n", AppConfig::Ble::DEVICE_NAME);

    BLEDevice::init(AppConfig::Ble::DEVICE_NAME);
    BLEDevice::setMTU(517);  // staat grotere berichten toe; de app onderhandelt de echte waarde

    bleServer = BLEDevice::createServer();
    bleServer->setCallbacks(new ServerCallbacks());

    bleServiceInstance = bleServer->createService(AppConfig::Ble::SERVICE_UUID);

    // Status/live data: bal -> app
    bleStatusChar = bleServiceInstance->createCharacteristic(
        AppConfig::Ble::CHAR_STATUS_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    bleStatusChar->addDescriptor(new BLE2902());
    bleStatusChar->setValue("Ready");

    // Commando's: app -> bal
    bleCommandChar = bleServiceInstance->createCharacteristic(
        AppConfig::Ble::CHAR_COMMAND_UUID,
        BLECharacteristic::PROPERTY_WRITE
    );
    bleCommandChar->setCallbacks(new CommandCallbacks());

    // Game data: app -> bal (chunks)
    bleGameChar = bleServiceInstance->createCharacteristic(
        AppConfig::Ble::CHAR_GAME_UUID,
        BLECharacteristic::PROPERTY_WRITE
    );
    bleGameChar->setCallbacks(new GameCallbacks());

    bleServiceInstance->start();

    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(AppConfig::Ble::SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06);
    pAdvertising->setMinPreferred(0x12);
    BLEDevice::startAdvertising();

    Serial.println("[BLE] Advertising started. Waiting for client connection...");
}

bool isBleClientConnected() {
    return bleDeviceConnected;
}

void updateBleStatus(const String& statusText) {
    if (bleStatusChar) {
        bleStatusChar->setValue(statusText.c_str());
        if (bleDeviceConnected) {
            bleStatusChar->notify();
        }
    }
}

bool hasNewCommand() {
    return newCommandAvailable;
}

String getLastCommand() {
    newCommandAvailable = false;
    return lastReceivedCommand;
}

// Wordt elke loop-iteratie in main.cpp aangeroepen.
// Geeft de status van de laatste game-overdracht terug (en reset die).
GameRxStatus pollGameRx(String& jsonOut) {
    GameRxStatus status = gameRxStatus;
    if (status == GameRxStatus::None) return status;

    if (status == GameRxStatus::Complete) {
        jsonOut = gameBuffer;
    }
    gameBuffer = "";
    gameRxStatus = GameRxStatus::None;
    return status;
}
