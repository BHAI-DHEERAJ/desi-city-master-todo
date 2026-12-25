# Architecture

## Platform and rendering

The Android application uses NativeActivity, native app glue, EGL and OpenGL ES 3.0. Window lifecycle events recreate GPU resources. The renderer loads OBJ/MTL meshes and PPM textures, batches instances by mesh and material, culls against the camera frustum and renders a directional shadow map. The HUD provides touch controls, region travel and map attribution.

Imported character meshes carry simplified joint groups for a procedural walking cycle. Model paths and color textures are registered in `include/desi/model_catalog.hpp`. The source assets and their provenance are stored under `models/imported/`.

The crowd renderer loads compact DNC1 meshes with per-vertex limb weights, near and far detail levels, color maps and normal maps. Instance data selects clothing palettes and movement poses. The crowd catalog is in `include/desi/crowd_catalog.hpp`.

## World

`World` streams a 5 × 5 neighborhood of 32-metre cells. The Mumbai feature database is loaded into a spatial index. Roads and bridges are short oriented segments, buildings and parks use oriented bounding boxes, and water is classified on a cell grid. Water blocks movement except on bridge segments. Feature data is an approximation of the OpenStreetMap source.

Outside Mumbai, `maps/phases/` defines district layouts. Desert, forest, cyber city, village and base phases use separate geometry rules. Other areas have a repeating procedural background. Collision uses horizontal bounds and subdivided movement. The pause menu offers travel to six destinations.

## Gameplay

`Game` handles walking, vehicle entry and exit, steering, acceleration and local save/load. NPCs use deterministic movement. The base contains unarmed uniformed staff. Traffic, interiors, detailed navigation, schedules and most simulation systems remain planned.

Mumbai traffic follows indexed road paths derived from the OSM extract. Police patrols can issue proximity-based speeding citations. Player sprinting, jumping, stamina and short role-based conversations are implemented. Interiors, full navigation and schedules remain planned.

## Validation and limits

Host CMake tests cover world loading, movement, travel and OBJ parsing. GitHub Actions validates textures, models, map features and shaders, then builds an ARM64 Android APK. Asset loading and world generation are synchronous. Device performance and long-session behavior need physical testing.

## Miami streaming

Miami uses 512 m map tiles. The world loads the tiles intersecting the streamed neighborhood and evicts distant tiles. Tile data contains city features, water cells and traffic routes. Source and license details are in [the Miami map guide](maps/osm/miami/README.md).
