#pragma once
#include "desi/world.hpp"
#include <array>

namespace desi {
inline constexpr std::array<const char*,24> crowdNames={{
    "afghan-man-in-perahan-tunban", "arab-man-in-thobe", "arab-woman-in-abaya",
    "businesswoman-character", "chinese-man-in-casual-clothes", "chinese-woman-in-casual-clothes",
    "construction-worker-character", "man-in-black-suit", "man-in-business-suit",
    "man-in-casual-clothes", "man-in-winter-coat", "office-worker-character",
    "police-officer-character", "realistic-female-character", "realistic-guy", "realistic-human",
    "realistic-male-character", "realistic-man", "realistic-old-man", "realistic-person",
    "realistic-woman", "realistic-young-man", "walking-pedestrian-man", "woman-in-casual-clothes"
}};
inline constexpr unsigned policeCrowd=12;
inline constexpr std::array<Vec3,5> crowdPalettes={{
    {1,1,1}, {0.42f,0.72f,1.0f}, {1.0f,0.54f,0.30f},
    {0.50f,0.85f,0.58f}, {0.90f,0.53f,0.86f}
}};
inline constexpr bool isCrowd(MeshKind kind) {
    return kind>=MeshKind::Crowd0 && kind<=MeshKind::Crowd23;
}
inline constexpr MeshKind crowdKind(unsigned index) {
    return static_cast<MeshKind>(static_cast<unsigned>(MeshKind::Crowd0)+index%crowdNames.size());
}
}
