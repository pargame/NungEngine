#pragma once

#include <cmath>
#include "core/Math3D.hpp"

namespace nung {

struct Box3 {
    Vec3 center{};
    Vec3 size{};
};

inline bool boxesOverlap(const Box3& a, const Box3& b) noexcept {
    const float dx = std::fabs(a.center.x - b.center.x);
    const float dy = std::fabs(a.center.y - b.center.y);
    const float dz = std::fabs(a.center.z - b.center.z);
    return dx <= (a.size.x + b.size.x) * 0.5f &&
           dy <= (a.size.y + b.size.y) * 0.5f &&
           dz <= (a.size.z + b.size.z) * 0.5f;
}

} // namespace nung
