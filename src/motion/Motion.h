#pragma once

#include "interfaces/IMotion.h"
#include "interfaces/IMotionSensor.h"
#include "motion/Orientation.h"
#include <stdint.h>

struct MotionState {
  uint32_t timestampMs = 0;
  float angularSpeed = 0.0f;           // rad/s, including rotation around vertical
  float angularLevel = 0.0f;           // 0..1
  float rollingSpeed = 0.0f;           // rad/s, perpendicular to gravity
  float rollingLevel = 0.0f;           // 0..1, linear
  float responsiveRollingLevel = 0.0f; // 0..1, more sensitive at low speed
  float rollingDirection = 0.0f;       // -1..1, world Y component
  float linearAcceleration = 0.0f;    // g, estimated without gravity
  float accelerationLevel = 0.0f;     // 0..1, with fast attack and decay
  float activityLevel = 0.0f;         // 0..1, combined rolling and acceleration
  bool angularSpeedValid = false;
  bool rollingSpeedValid = false;
  bool rollingDirectionValid = false;
  bool linearAccelerationValid = false;
  bool angularMoving = false;
  bool moving = false;
  bool movementStarted = false;
};

class Motion : public IMotion {
private:
  IMotionSensor &sensor_;
  Vector3 gyroscope_;
  Vector3 acceleration_;
  Orientation &orientation_;
  MotionState state_;
  bool activityTimestampValid_ = false;
  uint32_t activityTimestampMs_ = 0;

  void resetMotion();
  void updateAngularMotion(const Vector3 &gyro);
  void updateRollingMotion(const Vector3 &gyro, const Quaternion &orientation);
  void updateLinearAcceleration(const Vector3 &accel, const Quaternion &orientation);
  void updateActivity(uint32_t now);

public:
  Motion(IMotionSensor &sensor, Orientation &orientation);

  bool begin() override;
  bool update() override;
  bool clearMotionInterrupt() override;

  const Vector3 &getAccelerationValue() const;
  const Vector3 &getGyroscopeValue() const;
  const MotionState &state() const override { return state_; }
  bool getRollingSpeed(float &radiansPerSecond) const;
  bool getRollingDirection(float &direction) const;
  bool getLinearAcceleration(float &g) const;
};
