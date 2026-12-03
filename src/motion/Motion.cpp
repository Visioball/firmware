#include "Motion.h"
#include "../configuration/config.h"
#include "spatial/Spatial.h"

#include <cmath>

namespace {
constexpr float DEGREES_TO_RADIANS = 0.01745329252f;

float clampUnit(float value) {
  return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}
}

Motion::Motion(IMotionSensor &sensor, Orientation &orientation)
    : sensor_(sensor), orientation_(orientation) {}

bool Motion::begin() {
  orientation_.reset();
  resetMotion();
  return sensor_.begin();
}

bool Motion::clearMotionInterrupt() { return sensor_.clearMotionInterrupt(); }

bool Motion::update() {
  MotionSample sample;
  if (!sensor_.read(sample)) {
    orientation_.reset();
    resetMotion();
    return false;
  }

  acceleration_ = sample.acceleration;
  gyroscope_ = sample.gyroscope;
  state_.timestampMs = sample.timestampMs;
  updateAngularMotion(sample.gyroscope);
  orientation_.update(sample);
  Quaternion orientation;
  if (orientation_.getOrientation(orientation)) {
    updateRollingMotion(sample.gyroscope, orientation);
    updateLinearAcceleration(sample.acceleration, orientation);
  } else {
    state_.rollingSpeedValid = false;
    state_.rollingDirectionValid = false;
    state_.linearAccelerationValid = false;
  }
  updateActivity(sample.timestampMs);
  return true;
}

void Motion::resetMotion() {
  state_ = {};
  activityTimestampValid_ = false;
}

void Motion::updateAngularMotion(const Vector3 &gyro) {
  const float speed = std::hypot(std::hypot(gyro.x, gyro.y), gyro.z) * DEGREES_TO_RADIANS;
  if (!std::isfinite(speed)) {
    state_.angularSpeedValid = false;
    state_.angularSpeed = 0.0f;
    state_.angularLevel = 0.0f;
    state_.angularMoving = false;
    return;
  }
  state_.angularSpeed += Config::Motion::ANGULAR_SMOOTHING * (speed - state_.angularSpeed);
  state_.angularSpeedValid = true;
  state_.angularMoving = state_.angularSpeed > Config::Motion::STATIONARY_THRESHOLD;
  state_.angularLevel = clampUnit(state_.angularSpeed /
                                  (Config::Motion::MOTION_GAIN * DEGREES_TO_RADIANS));
}

void Motion::updateLinearAcceleration(const Vector3 &accel, const Quaternion &orientation) {
  const Vector3 world = Spatial::rotateToWorld(accel, orientation);
  const float magnitude = std::hypot(std::hypot(world.x, world.y), world.z - 1.0f);
  state_.linearAccelerationValid = std::isfinite(magnitude);
  if (state_.linearAccelerationValid) state_.linearAcceleration = magnitude;
}

void Motion::updateRollingMotion(const Vector3 &gyro, const Quaternion &q) {
  const Vector3 up = Spatial::localUp(q);
  const float x = gyro.y * up.z - gyro.z * up.y;
  const float y = gyro.z * up.x - gyro.x * up.z;
  const float z = gyro.x * up.y - gyro.y * up.x;
  const float speed = std::hypot(std::hypot(x, y), z) * DEGREES_TO_RADIANS;
  if (!std::isfinite(speed)) {
    state_.rollingSpeedValid = false;
    state_.rollingDirectionValid = false;
    return;
  }

  state_.rollingSpeed = state_.rollingSpeedValid
                      ? state_.rollingSpeed + Config::Motion::ROLLING_SMOOTHING * (speed - state_.rollingSpeed)
                      : speed;
  state_.rollingSpeedValid = true;
  if (speed <= Config::Motion::STATIONARY_THRESHOLD) {
    state_.rollingDirectionValid = false;
    return;
  }

  // World Y velocity is opposite to the world X angular velocity.
  const Vector3 worldGyro = Spatial::rotateToWorld(gyro, q);
  const float direction = -worldGyro.x * DEGREES_TO_RADIANS / speed;
  if (!std::isfinite(direction)) {
    state_.rollingDirectionValid = false;
    return;
  }
  state_.rollingDirection = state_.rollingDirectionValid
                          ? state_.rollingDirection + Config::Motion::ROLLING_SMOOTHING *
                              (direction - state_.rollingDirection)
                          : direction;
  if (state_.rollingDirection < -1.0f) state_.rollingDirection = -1.0f;
  if (state_.rollingDirection > 1.0f) state_.rollingDirection = 1.0f;
  state_.rollingDirectionValid = true;
}

void Motion::updateActivity(uint32_t now) {
  const float speed = state_.rollingSpeedValid ? state_.rollingSpeed : 0.0f;
  const float acceleration = state_.linearAccelerationValid ? state_.linearAcceleration : 0.0f;
  state_.rollingLevel = clampUnit((speed - Config::Motion::STATIONARY_THRESHOLD) /
      (Config::Motion::MAX_ROLLING_SPEED - Config::Motion::STATIONARY_THRESHOLD));
  state_.responsiveRollingLevel = std::sqrt(state_.rollingLevel);
  const float accelLevel = std::sqrt(clampUnit(
      (acceleration - Config::Motion::ACCEL_DEADBAND) /
      (Config::Motion::MAX_LINEAR_ACCEL - Config::Motion::ACCEL_DEADBAND)));
  if (!activityTimestampValid_ || accelLevel >= state_.accelerationLevel) {
    state_.accelerationLevel = accelLevel;
  } else {
    const uint32_t elapsedMs = now - activityTimestampMs_;
    const float decay = std::exp(-static_cast<float>(elapsedMs) / 150.0f);
    state_.accelerationLevel = accelLevel + (state_.accelerationLevel - accelLevel) * decay;
  }
  activityTimestampMs_ = now;
  activityTimestampValid_ = true;
  state_.activityLevel = state_.responsiveRollingLevel > state_.accelerationLevel
                             ? state_.responsiveRollingLevel : state_.accelerationLevel;
  state_.movementStarted = false;
  if (!state_.moving && (speed > Config::Motion::STATIONARY_THRESHOLD + 0.2f ||
                         acceleration > Config::Motion::ACCEL_DEADBAND + 0.04f)) {
    state_.moving = true;
    state_.movementStarted = true;
  } else if (speed <= Config::Motion::STATIONARY_THRESHOLD &&
             acceleration <= Config::Motion::ACCEL_DEADBAND &&
             state_.accelerationLevel < 0.02f) {
    state_.moving = false;
  }
}

const Vector3 &Motion::getAccelerationValue() const { return Motion::acceleration_; }

const Vector3 &Motion::getGyroscopeValue() const { return Motion::gyroscope_; }

bool Motion::getRollingSpeed(float &radiansPerSecond) const {
  if (!state_.rollingSpeedValid) return false;
  radiansPerSecond = state_.rollingSpeed;
  return true;
}

bool Motion::getRollingDirection(float &direction) const {
  if (!state_.rollingDirectionValid) return false;
  direction = state_.rollingDirection;
  return true;
}

bool Motion::getLinearAcceleration(float &g) const {
  if (!state_.linearAccelerationValid) return false;
  g = state_.linearAcceleration;
  return true;
}
