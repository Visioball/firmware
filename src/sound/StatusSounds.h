#pragma once

#include <stddef.h>
#include <stdint.h>

#include "../configuration/config.h"

enum class StatusSound : uint8_t {
    Startup,
    ChargerConnected,
    ChargerDisconnected,
    BluetoothConnected,
    BluetoothDisconnected,
    LowBattery
};

constexpr uint8_t statusSoundFlag(StatusSound sound) {
    return static_cast<uint8_t>(1U << static_cast<uint8_t>(sound));
}

class StatusSoundEvents {
public:
    uint8_t update(bool chargerConnected, bool connected, bool batteryAvailable,
                   uint8_t batteryPercent, uint32_t now) {
        uint8_t events = 0;
        if (!initialized_) {
            stableChargerConnected_ = candidateChargerConnected_ = chargerConnected;
            chargerChangedAt_ = now;
            initialized_ = true;
        }
        if (chargerConnected != candidateChargerConnected_) {
            candidateChargerConnected_ = chargerConnected;
            chargerChangedAt_ = now;
        }
        if (candidateChargerConnected_ != stableChargerConnected_ &&
            static_cast<uint32_t>(now - chargerChangedAt_) >= Config::Ota::CHARGER_DEBOUNCE_MS) {
            stableChargerConnected_ = candidateChargerConnected_;
            events |= statusSoundFlag(stableChargerConnected_ ? StatusSound::ChargerConnected
                                                              : StatusSound::ChargerDisconnected);
        }
        if (connected != connected_) {
            connected_ = connected;
            events |= statusSoundFlag(connected ? StatusSound::BluetoothConnected
                                                : StatusSound::BluetoothDisconnected);
        }
        if (batteryAvailable) {
            if (batteryPercent <= Config::Energy::EMPTY_BATTERY_PERCENT) emptyBattery_ = true;
            else if (batteryPercent > Config::Energy::EMPTY_BATTERY_RECOVERY_PERCENT) emptyBattery_ = false;
        }
        warningEnabled_ = emptyBattery_ && batteryAvailable && !chargerConnected &&
                          !stableChargerConnected_;
        if (!warningEnabled_) {
            warningSent_ = false;
        } else if (!warningSent_ ||
                   static_cast<uint32_t>(now - lastWarningAt_) >= Config::Energy::EMPTY_BATTERY_WARNING_MS) {
            events |= statusSoundFlag(StatusSound::LowBattery);
            warningSent_ = true;
            lastWarningAt_ = now;
        }
        return events;
    }

    bool warningEnabled() const { return warningEnabled_; }

private:
    bool initialized_ = false;
    bool stableChargerConnected_ = false;
    bool candidateChargerConnected_ = false;
    bool connected_ = false;
    bool emptyBattery_ = false;
    bool warningEnabled_ = false;
    bool warningSent_ = false;
    uint32_t chargerChangedAt_ = 0;
    uint32_t lastWarningAt_ = 0;
};

struct StatusSoundNote {
    uint8_t midi;
    uint16_t durationMs;
};

struct StatusSoundMelody {
    const StatusSoundNote* notes;
    size_t count;
};

inline StatusSoundMelody statusSoundMelody(StatusSound sound) {
    static constexpr StatusSoundNote STARTUP[] = {{72, 140}, {76, 140}, {79, 140}, {84, 260}};
    static constexpr StatusSoundNote CHARGER_ON[] = {{72, 110}, {79, 110}, {84, 220}};
    static constexpr StatusSoundNote CHARGER_OFF[] = {{84, 140}, {79, 140}, {72, 220}};
    static constexpr StatusSoundNote BLUETOOTH_ON[] = {{74, 130}, {81, 260}};
    static constexpr StatusSoundNote BLUETOOTH_OFF[] = {{81, 170}, {74, 260}};
    static constexpr StatusSoundNote LOW_BATTERY[] = {{67, 140}, {67, 180}, {64, 220}};
    switch (sound) {
    case StatusSound::Startup: return {STARTUP, sizeof(STARTUP) / sizeof(STARTUP[0])};
    case StatusSound::ChargerConnected: return {CHARGER_ON, sizeof(CHARGER_ON) / sizeof(CHARGER_ON[0])};
    case StatusSound::ChargerDisconnected: return {CHARGER_OFF, sizeof(CHARGER_OFF) / sizeof(CHARGER_OFF[0])};
    case StatusSound::BluetoothConnected: return {BLUETOOTH_ON, sizeof(BLUETOOTH_ON) / sizeof(BLUETOOTH_ON[0])};
    case StatusSound::BluetoothDisconnected: return {BLUETOOTH_OFF, sizeof(BLUETOOTH_OFF) / sizeof(BLUETOOTH_OFF[0])};
    case StatusSound::LowBattery: return {LOW_BATTERY, sizeof(LOW_BATTERY) / sizeof(LOW_BATTERY[0])};
    }
    return {nullptr, 0};
}

class StatusSoundSequence {
public:
    struct Step {
        int midi = -1;
        bool release = false;
    };

    bool enqueue(StatusSound sound) {
        if (pendingCount_ == CAPACITY) return false;
        pending_[pendingCount_++] = sound;
        return true;
    }

    void cancelLowBattery() {
        size_t kept = 0;
        for (size_t i = 0; i < pendingCount_; ++i) {
            if (pending_[i] != StatusSound::LowBattery) pending_[kept++] = pending_[i];
        }
        pendingCount_ = kept;
        if (playing_ && current_ == StatusSound::LowBattery) {
            playing_ = false;
            releasePending_ = true;
        }
    }

    bool busy() const { return playing_ || pendingCount_ != 0 || releasePending_; }

    Step update(uint32_t now) {
        Step step;
        step.release = releasePending_;
        releasePending_ = false;
        if (!playing_ && pendingCount_ != 0) {
            current_ = pending_[0];
            for (size_t i = 1; i < pendingCount_; ++i) pending_[i - 1] = pending_[i];
            --pendingCount_;
            startedAt_ = now;
            noteIndex_ = SIZE_MAX;
            released_ = true;
            playing_ = true;
        }
        if (!playing_) return step;

        const StatusSoundMelody melody = statusSoundMelody(current_);
        const uint32_t elapsed = now - startedAt_;
        uint32_t noteStart = 0;
        size_t index = 0;
        while (index < melody.count && elapsed >= noteStart + melody.notes[index].durationMs) {
            noteStart += melody.notes[index++].durationMs;
        }
        if (index != noteIndex_) {
            step.release = true;
            noteIndex_ = index;
            released_ = false;
            if (index < melody.count) step.midi = melody.notes[index].midi;
        }
        if (!released_ && (index == melody.count || elapsed - noteStart >= 90)) {
            step.release = true;
            step.midi = -1;
            released_ = true;
        }
        if (index == melody.count && elapsed - noteStart >= 300) playing_ = false;
        return step;
    }

private:
    static constexpr size_t CAPACITY = 8;
    StatusSound pending_[CAPACITY]{};
    size_t pendingCount_ = 0;
    StatusSound current_ = StatusSound::Startup;
    bool playing_ = false;
    bool released_ = true;
    bool releasePending_ = false;
    uint32_t startedAt_ = 0;
    size_t noteIndex_ = SIZE_MAX;
};
