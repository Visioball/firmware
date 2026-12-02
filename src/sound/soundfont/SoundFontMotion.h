#pragma once

#include "motion/Motion.h"
#include <stdint.h>

class SoundFontMotion {
public:
    void setMotion(const MotionState &motion) {
        rollingLevel_ = motion.responsiveRollingLevel;
        direction_ = motion.rollingDirectionValid ? motion.rollingDirection : 0.0f;
        level_ = motion.activityLevel;
        if (motion.movementStarted) progress_ = nextNote_;
    }

    void resetMotion() {
        level_ = 0.0f;
        rollingLevel_ = 0.0f;
        direction_ = 0.0f;
    }

    float level() const { return level_; }
    float intervalSeconds() const { return 1.0f / (0.625f + 14.375f * level_); }
    float velocity() const { return 0.29f + 0.56f * level_; }

    int note(unsigned int choice) const {
        static const int notes[] = {48, 50, 52, 55, 57, 60, 62, 64,
                                    67, 69, 72, 74, 76, 79, 81};
        const int first = static_cast<int>(rollingLevel_ * (8.0f + 2.0f * direction_) + 0.5f);
        return notes[first + choice % 5];
    }

    bool advance(float step) {
        progress_ += step;
        if (progress_ < nextNote_) return false;
        progress_ -= nextNote_;
        return true;
    }

    void setNextInterval(unsigned int randomPercent) {
        nextNote_ = randomPercent / 100.0f;
    }

private:
    float level_ = 0.0f;
    float rollingLevel_ = 0.0f;
    float direction_ = 0.0f;
    float progress_ = 0.0f;
    float nextNote_ = 1.0f;
};
