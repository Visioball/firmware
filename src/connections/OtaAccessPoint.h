#pragma once

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
namespace OtaAccessPoint {
void begin();
void update();
void setEnabled(bool enabled);
bool active();
void confirmBoot();
}
#endif
