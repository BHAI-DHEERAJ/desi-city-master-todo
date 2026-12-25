#pragma once
#include "desi/world.hpp"
#include <array>

namespace desi {
inline constexpr std::array<MeshKind,8> trafficModels={{
    MeshKind::CarA,MeshKind::CarB,MeshKind::CarC,MeshKind::CarD,MeshKind::CarE,
    MeshKind::Motorcycle,MeshKind::Scooter,MeshKind::ScooterAlt
}};
inline constexpr std::array<Vec3,9> trafficPaints={{
    {1,1,1},{0.25f,0.49f,0.85f},{0.85f,0.24f,0.19f},{0.24f,0.69f,0.42f},
    {0.95f,0.68f,0.24f},{0.32f,0.35f,0.40f},{0.72f,0.72f,0.74f},
    {0.53f,0.30f,0.70f},{0.22f,0.70f,0.75f}
}};
inline constexpr bool isTrafficModel(MeshKind kind) {
    return (kind>=MeshKind::CarA && kind<=MeshKind::CarF) ||
           (kind>=MeshKind::Motorcycle && kind<=MeshKind::ScooterAlt);
}
inline constexpr bool isBike(MeshKind kind) {
    return kind>=MeshKind::Motorcycle && kind<=MeshKind::ScooterAlt;
}
inline constexpr Vec3 vehicleSize(MeshKind kind) {
    return isBike(kind)?Vec3{0.85f,1.30f,2.10f}:Vec3{2.15f,1.48f,4.0f};
}
}
