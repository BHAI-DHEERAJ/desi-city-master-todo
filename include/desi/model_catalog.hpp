#pragma once
#include "desi/world.hpp"
#include <array>

namespace desi {
// Paths are relative to the APK assets directory and follow MeshKind order.
inline constexpr std::array<const char*,static_cast<unsigned>(MeshKind::Crowd0)> modelPaths={
    "",
    "models/props/bollard/bollard.obj",
    "models/imported/man/model.obj",
    "models/imported/woman_a/model.obj",
    "models/imported/woman_b/model.obj",
    "models/imported/woman_c/model.obj",
    "models/imported/hatchback/model.obj",
    "models/imported/range_rover/model.obj",
    "models/imported/sports_car/model.obj",
    "models/imported/ferrari_f40/model.obj",
    "models/imported/toyota_hilux/model.obj",
    "models/imported/bmw/model.obj",
    "models/buildings/house_a/body.obj",
    "models/buildings/house_b/body.obj",
    "models/buildings/house_c/body.obj",
    "models/environment/tree/body.obj",
    "models/imported/motorcycle/model.obj",
    "models/imported/scooter/model.obj",
    "models/imported/scooter_alt/model.obj",
    "models/environment/dune/dune.obj"
};
inline constexpr const char* houseFittingsPath="models/buildings/house_details/fittings.obj";
inline constexpr std::array<const char*,static_cast<unsigned>(MeshKind::Crowd0)> modelTextures={
    "", "", "", "models/imported/woman_a/color.ppm", "", "",
    "models/imported/hatchback/color.ppm", "models/imported/range_rover/color.ppm",
    "models/imported/sports_car/color.ppm", "", "", "",
    "", "", "", "", "models/imported/motorcycle/color.ppm", "", "models/imported/scooter_alt/color.ppm", ""
};
}
