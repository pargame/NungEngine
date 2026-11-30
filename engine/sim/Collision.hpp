#pragma once

#include <algorithm>
#include "core/Math3D.hpp"

namespace nung {

struct VerticalCapsule {
    Vec3  base{};         // Feet position (y = ground contact)
    float radius = 0.45f;
    float halfSegment = 0.25f;

    constexpr float bottomY() const noexcept { return base.y + radius; }
    constexpr float topY() const noexcept { return base.y + radius + halfSegment * 2.0f; }
    constexpr float centerY() const noexcept { return base.y + radius + halfSegment; }
    constexpr float totalHeight() const noexcept { return (radius + halfSegment) * 2.0f; }
};

struct Sphere {
    Vec3  center{};
    float radius = 0.5f;
};

inline bool capsuleOverlapsSphere(const VerticalCapsule& cap, const Sphere& sph) noexcept {
    const float clampedY = std::clamp(sph.center.y, cap.bottomY(), cap.topY());
    const float dx = sph.center.x - cap.base.x;
    const float dy = sph.center.y - clampedY;
    const float dz = sph.center.z - cap.base.z;
    const float rSum = cap.radius + sph.radius;
    return (dx * dx + dy * dy + dz * dz) <= (rSum * rSum);
}

} // namespace nung
