#pragma once
#include <cmath>

namespace hp {

struct Vec3 {
  float x = 0, y = 0, z = 0;
};

struct ScreenPoint {
  float x = 0, y = 0, depth = 0;
};

// Perspective projection from a position + pitch/yaw (degrees, Minecraft convention:
// yaw 0 faces +Z, positive pitch looks down) and a vertical FOV in degrees.
inline bool worldToScreen(const Vec3 &p, const Vec3 &cam, float pitchDeg,
                          float yawDeg, float fovDeg, float w, float h,
                          ScreenPoint &out) {
  constexpr float kD2R = 0.01745329252f;
  const float yaw = yawDeg * kD2R, pitch = pitchDeg * kD2R;
  const float cp = std::cos(pitch), sp = std::sin(pitch);
  const float cy = std::cos(yaw), sy = std::sin(yaw);

  const Vec3 f{-sy * cp, -sp, cy * cp};      // forward
  const Vec3 r{-cy, 0.f, -sy};               // right  (= forward x up)
  const Vec3 u{r.y * f.z - r.z * f.y,        // up     (= right x forward)
               r.z * f.x - r.x * f.z,
               r.x * f.y - r.y * f.x};

  const Vec3 d{p.x - cam.x, p.y - cam.y, p.z - cam.z};
  const float z = d.x * f.x + d.y * f.y + d.z * f.z;
  if (z < 0.05f || h <= 0.f)
    return false;
  const float x = d.x * r.x + d.y * r.y + d.z * r.z;
  const float y = d.x * u.x + d.y * u.y + d.z * u.z;

  const float t = std::tan(fovDeg * kD2R * 0.5f);
  const float nx = x / (z * t * (w / h));
  const float ny = y / (z * t);
  if (std::fabs(nx) > 1.3f || std::fabs(ny) > 1.3f)
    return false;

  out.x = (nx * 0.5f + 0.5f) * w;
  out.y = (0.5f - ny * 0.5f) * h;
  out.depth = z;
  return true;
}

} // namespace hp
