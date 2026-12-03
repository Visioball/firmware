#include "Spatial.h"

Spatial::Spatial(const Orientation &orientation) : orientation_(orientation) {}

Vector3 Spatial::localUp(const Quaternion &q) {
  return {2.0f * (q.x * q.z - q.w * q.y),
          2.0f * (q.y * q.z + q.w * q.x),
          1.0f - 2.0f * (q.x * q.x + q.y * q.y)};
}

bool Spatial::getWorldPosition(const Vector3 &position,
                               Vector3 &worldPosition) const {
  Quaternion q;
  if (!orientation_.getOrientation(q)) {
    return false;
  }

  worldPosition = rotateToWorld(position, q);
  return true;
}

Vector3 Spatial::rotateToWorld(const Vector3 &vector, const Quaternion &q) {
  const float tx = 2 * (q.y * vector.z - q.z * vector.y);
  const float ty = 2 * (q.z * vector.x - q.x * vector.z);
  const float tz = 2 * (q.x * vector.y - q.y * vector.x);
  return {vector.x + q.w * tx + (q.y * tz - q.z * ty),
          vector.y + q.w * ty + (q.z * tx - q.x * tz),
          vector.z + q.w * tz + (q.x * ty - q.y * tx)};
}

bool Spatial::getUpValue(const Vector3 &position, float &value) const {
  Vector3 world;
  if (!getWorldPosition(position, world)) {
    return false;
  }
  value = world.z;
  return true;
}

bool Spatial::isUpperHalf(const Vector3 &position, bool &upper) const {
  float up;
  if (!getUpValue(position, up)) {
    return false;
  }
  upper = up >= 0;
  return true;
}
