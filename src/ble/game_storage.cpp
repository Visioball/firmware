#include "game_storage.h"
#include <LittleFS.h>

static const char* GAME_PATH = "/game.json";

bool initGameStorage() {
    // true = formatteer automatisch als het bestandssysteem nog leeg is
    if (!LittleFS.begin(true)) {
        Serial.println("[Game] LittleFS mount failed");
        return false;
    }
    Serial.println("[Game] LittleFS ready");
    return true;
}

bool saveGame(const String& json, String& idOut) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err) {
        Serial.printf("[Game] Invalid JSON: %s\n", err.c_str());
        return false;
    }

    if (!doc["id"].is<const char*>() || !doc["steps"].is<JsonArray>()) {
        Serial.println("[Game] JSON misses 'id' or 'steps'");
        return false;
    }

    idOut = doc["id"].as<String>();

    File file = LittleFS.open(GAME_PATH, "w");
    if (!file) {
        Serial.println("[Game] Could not open file for writing");
        return false;
    }

    size_t written = file.print(json);
    file.close();

    if (written != json.length()) {
        Serial.println("[Game] Write incomplete");
        return false;
    }

    Serial.printf("[Game] Saved game '%s' (%u bytes)\n", idOut.c_str(), (unsigned)written);
    return true;
}

bool loadGame(String& jsonOut) {
    if (!LittleFS.exists(GAME_PATH)) return false;

    File file = LittleFS.open(GAME_PATH, "r");
    if (!file) return false;

    jsonOut = file.readString();
    file.close();
    return jsonOut.length() > 0;
}
