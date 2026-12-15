#pragma once

#ifdef VISIOBALL_ESP32_S3_DEVKITC1_V11
namespace OtaAccessPoint {
void begin();
void setEnabled(bool enabled);
void update();
bool active();
void confirmBoot();
}
#endif
