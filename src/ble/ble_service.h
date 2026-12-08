#pragma once

#include <Arduino.h>
enum class GameRxStatus { None, Complete, TooLarge, LengthMismatch };
void initBle();

bool isBleClientConnected();

void updateBleStatus(const String& statusText);

void updateBleBattery(int batteryPercentage);
GameRxStatus pollGameRx(String& jsonOut);
bool hasNewCommand();
String getLastCommand();