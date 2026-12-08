#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>  // ArduinoJson versie 7

// src/game/game_storage.h
// Slaat de laatst ontvangen game op in het flashgeheugen (LittleFS),
// zodat de bal 'm ook na een herstart nog kan afspelen.

bool initGameStorage();
bool saveGame(const String& json, String& idOut);  // valideert de JSON en slaat op
bool loadGame(String& jsonOut);                    // leest de opgeslagen game