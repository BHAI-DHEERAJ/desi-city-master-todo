#pragma once
#include "desi/world.hpp"
#include <array>

namespace desi {
// Paths are relative to the APK assets directory and follow MeshKind order.
inline constexpr std::array<const char*,static_cast<unsigned>(MeshKind::Count)> modelPaths={
    "",
    "models/props/bollard/bollard.obj",
    "models/characters/player/player.obj",
    "models/characters/npcs/npc_a/npc_a.obj",
    "models/characters/npcs/npc_b/npc_b.obj",
    "models/characters/npcs/npc_c/npc_c.obj",
    "models/characters/npcs/npc_d/npc_d.obj",
    "models/vehicles/car_a/car_a.obj",
    "models/vehicles/car_b/car_b.obj",
    "models/vehicles/car_c/car_c.obj",
    "models/buildings/house_a/house_a.obj",
    "models/buildings/house_b/house_b.obj",
    "models/buildings/house_c/house_c.obj",
    "models/environment/tree/tree.obj",
    "models/characters/npcs/npc_a/npc_a_low.obj",
    "models/characters/npcs/npc_b/npc_b_low.obj",
    "models/characters/npcs/npc_c/npc_c_low.obj",
    "models/characters/npcs/npc_d/npc_d_low.obj"
};
}
