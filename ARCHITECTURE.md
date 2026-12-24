# Architecture

## Platform and lifecycle

`src/android_main.cpp` uses the NDK native app glue for window and input
events. EGL owns the display, surface and ES 3 context. Window termination
releases GPU resources. A new window recreates them from packaged assets.
Focus loss clears active touches. The game loop clamps long frame times.

## Rendering

`Renderer` loads shader and texture assets, builds a shared cube mesh and
loads the original OBJ models. Instances are grouped by mesh and material.
The renderer performs a directional depth-map pass, then draws the visible
scene with directional and local lighting, a filtered shadow lookup and
distance fog. A separate 2D pass draws the touch controls.

World-space UVs tile ground, road and concrete textures. Building facades
use mesh UVs. Frustum planes cull bounding spheres before scene submission.
The current point light represents a nearby street lamp. Shadow coverage is
limited to the area around the player. Player and NPC vertices carry joint IDs
for a procedural walk cycle in both the scene and shadow passes. Distant NPCs
use lower-detail meshes.

## World and movement

`World` deterministically generates 32-metre cells around the player and
evicts distant cells. Commercial, residential, industrial, park and river cells
have distinct layouts. Building and parked-car bounds support circle-versus-box collision.
Movement is subdivided and resolved along each horizontal axis. The camera
shortens its boom near obstacles. NPCs follow deterministic sidewalk paths.
Map phases define contiguous district sectors and are loaded from
`maps/phases/`. The runtime streams nearby geometry from those definitions.

The `Game` layer handles entry and exit, vehicle acceleration, steering and
collision. It serializes the player and vehicle state for local saving.

## Assets and tests

`tools/generate_textures.py` writes deterministic RGB PPM files.
`tools/generate_models.py` creates colored OBJ and MTL models and NPC LODs. Gradle stages
shaders, textures, models and data into the APK. `src/mesh.cpp` triangulates
OBJ faces and calculates missing normals. The host CMake target tests the
world, movement, frustum and mesh parser without Android.

## Boundaries

The renderer currently has a fixed set of meshes and materials. General
mesh registration, asynchronous loading, LOD, compressed textures, more
complete animation and profiling remain future work. World generation is
local and synchronous. Gameplay systems beyond movement and collision are
not implemented.
