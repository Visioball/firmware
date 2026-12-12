#pragma once
#include <stdint.h>
#include "light/Color.h"
#ifdef ARDUINO
#include <Arduino.h>
#endif

// =============================================================================
// Compile-time configuration. config.json is not loaded by the firmware.
// =============================================================================

namespace Config {
#if defined(ARDUINO)
    // Board-specific pin definitions
    namespace Pins {
#if defined(VISIOBALL_ESP32_S3_DEVKITC1_V11)
        constexpr uint8_t LED_DATA_1   = 40;
        constexpr uint8_t LED_DATA_2   = 39;

        // MAX98357A I2S amplifier
        constexpr uint8_t MAX98357_SD  = 4;
        constexpr uint8_t I2S_DATA     = 5;
        constexpr uint8_t I2S_BCK      = 6;
        constexpr uint8_t I2S_WS       = 7;

        // Shared active-low LED/audio load MOSFET; GPIO 16 is reserved for a future LED switch.
        constexpr uint8_t LOAD_MOSFET  = 15;

        // BMI270 SPI
        constexpr uint8_t BMI270_CS    = 10;
        constexpr uint8_t SPI_MOSI     = 11;
        constexpr uint8_t SPI_SCK      = 12;
        constexpr uint8_t SPI_MISO     = 13;
        constexpr uint8_t BMI270_INT1  = 14;
        constexpr uint8_t BATTERY_ADC  = 9;
        constexpr uint8_t CHARGING_DETECT = 8;
#elif defined(VISIOBALL_BMI270)
        // Seeed XIAO ESP32S3
        constexpr uint8_t LED_DATA      = D5;

        // I2S Audio
        constexpr uint8_t I2S_BCK       = 2;    // D1
        constexpr uint8_t I2S_WS        = 1;    // D0
        constexpr uint8_t I2S_DATA      = 3;    // D2

        // BMI270 SPI Motion Sensor
        constexpr uint8_t BMI270_CS     = D3;   // GPIO 4
        constexpr uint8_t SPI_SCK       = D8;   // GPIO 7
        constexpr uint8_t SPI_MOSI      = D9;   // GPIO 8
        constexpr uint8_t SPI_MISO      = D10;  // GPIO 9
        constexpr uint8_t BMI270_INT1   = D6;   // GPIO 43
        constexpr uint8_t BMI270_INT2   = D7;   // GPIO 44
#else
        // MPU9250 I2C Motion Sensor
        constexpr uint8_t MPU9250_SDA   = 16;
        constexpr uint8_t MPU9250_SCL   = 17;
        constexpr uint8_t LED_DATA      = 18;
#endif
    }
#endif

    // Audio Engine & DSP Configuration
    namespace Sound {
        constexpr float DEFAULT_VOLUME  = 1.0f;     // 1% startup volume
        constexpr float STATUS_VOLUME = 10.0f;      // Independent of playback volume
        constexpr float MAX_VOLUME      = 100.0f;
        constexpr float OUTPUT_GAIN     = 1.9952623f; // +6 dB; 1.0 disables extra gain
        constexpr int   DEFAULT_BLOCK_SIZE = 128;   // 128 or 256 samples
    }

    namespace Light {
        constexpr bool SECOND_OUTPUT_ENABLED = false;               // DevKit: GPIO 39 sends LEDs 37-72
        constexpr Color EMPTY_BATTERY_COLOR = {255, 0, 0, 0};       //RED
        constexpr Color LOW_BATTERY_COLOR = {255, 96, 0, 0};        //ORANGE
        constexpr Color MEDIUM_BATTERY_COLOR = {255, 255, 0, 0};    //YELLOW
        constexpr Color HIGH_BATTERY_COLOR = {128, 255, 0, 0};      //LIME
        constexpr Color FULL_BATTERY_COLOR = {0, 255, 0, 0};        //GREEN
    }

    namespace System {
        constexpr uint32_t TASK_DELAY_MS = 1; // Previous: 5 ms
    }

    // Motion Sensor Parameters
    namespace Motion {
        constexpr float MOTION_GAIN          = 180.0f;
        constexpr float STATIONARY_THRESHOLD = 0.4f;
        constexpr float ANGULAR_SMOOTHING    = 0.5f; // Previous: 0.3f
        constexpr float ROLLING_SMOOTHING    = 0.5f; // Previous: 0.3f
        constexpr float MAX_ROLLING_SPEED = 24.0f; // rad/s: 3 m/s at 12.5 cm radius
        constexpr float ACCEL_DEADBAND = 0.06f; // g
        constexpr float MAX_LINEAR_ACCEL = 0.6f; // g
        static_assert(MAX_ROLLING_SPEED > STATIONARY_THRESHOLD,
                      "MAX_ROLLING_SPEED must exceed STATIONARY_THRESHOLD");
        static_assert(MAX_LINEAR_ACCEL > ACCEL_DEADBAND,
                      "MAX_LINEAR_ACCEL must exceed ACCEL_DEADBAND");
        static_assert(ANGULAR_SMOOTHING > 0.0f && ANGULAR_SMOOTHING <= 1.0f,
                      "ANGULAR_SMOOTHING must be greater than 0 and at most 1");
        static_assert(ROLLING_SMOOTHING > 0.0f && ROLLING_SMOOTHING <= 1.0f,
                      "ROLLING_SMOOTHING must be greater than 0 and at most 1");
    }

    namespace Energy {
        constexpr uint32_t INACTIVITY_MS = 60 * 1000;                  // 1 minute
        constexpr uint32_t LOST_CONNECTION_INACTIVITY_MS = 10 * 60 * 1000; // 10 minutes
        constexpr uint32_t BATTERY_REFRESH_MS = 10 * 1000;           // 10 seconds
        constexpr uint32_t CHARGING_SAMPLE_INTERVAL_MS = 60 * 1000;  // 1 minute
        constexpr int32_t CHARGING_RISE_MV_PER_MINUTE = 15;
        constexpr uint8_t CHARGING_CONFIRM_INTERVALS = 2;
        constexpr uint16_t FULL_BATTERY_MILLIVOLTS = 4180;
        constexpr uint16_t FULL_RECOVERY_MILLIVOLTS = 4150;
        constexpr uint8_t FULL_STABLE_INTERVALS = 2;
        constexpr uint8_t EMPTY_BATTERY_PERCENT = 10;
        constexpr uint8_t LOW_BATTERY_PERCENT = 25;
        constexpr uint8_t MEDIUM_BATTERY_PERCENT = 50;
        constexpr uint8_t HIGH_BATTERY_PERCENT = 75;
        constexpr uint8_t EMPTY_BATTERY_RECOVERY_PERCENT = 15; 
        constexpr uint32_t EMPTY_BATTERY_WARNING_MS = 10 * 1000;
        constexpr uint32_t INTERRUPT_RETRY_MS = 1000;                 // 1 second
        constexpr uint32_t BATTERY_DIVIDER_TOP_OHMS = 47000;
        constexpr uint32_t BATTERY_DIVIDER_BOTTOM_OHMS = 100000;
    }

    namespace Ota {
        constexpr char ACCESS_POINT_SSID[] = "VISIOBALL_OTA";
        constexpr uint32_t CHARGER_DEBOUNCE_MS = 300;
        constexpr uint32_t RETRY_INTERVAL_MS = 5000;
        constexpr uint32_t DISCONNECT_GRACE_MS = 60 * 1000;
    }
}
