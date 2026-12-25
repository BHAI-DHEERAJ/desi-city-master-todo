# Master TODO

## Phase 0 — Repository and tools

- [x] Preserve the original brief and add the custom-engine brief.
- [x] Set up native CMake, Android Gradle and GitHub Actions.
- [x] Document build steps and asset provenance.
- [x] Verify the first GitHub Actions APK artifact and its packaged assets.
- [ ] Verify physical installation on an Android phone.

## Phase 1 — Renderer and playable foundation

- [x] Implement NativeActivity lifecycle and EGL context management.
- [x] Implement GLES 3 shaders, mesh buffers, textures and materials.
- [x] Add directional and local lighting, shadows and frustum culling.
- [x] Add instanced draws and an OBJ loader.
- [x] Add streamed prototype cells, collision, third-person camera and touch controls.
- [x] Add pause/resume and host tests.
- [ ] Verify rendering, lifecycle and controls on an Android phone.
- [x] Add reduced NPC meshes and distance-based detail selection.
- [ ] Add compressed assets, asynchronous loading and profiling.

## Phase 2 — City district

- [x] Add original houses, parked cars, trees and varied district layouts.
- [x] Add hand-authored OBJ and MTL source for characters, vehicles and houses.
- [x] Split the world into loadable map phases and organize individual OBJ and MTL assets.
- [x] Import the Mumbai waterfront extract with roads, buildings, parks and bridge segments.
- [x] Add separate desert, forest, cyber city, village and base phases with region travel.
- [x] Import licensed character and vehicle sources and record attribution.
- [ ] Replace prototype geometry with authored buildings, streets and props.
- [ ] Add terrain variation, water, vegetation, weather and day/night lighting.
- [ ] Expand chunk streaming and test boundary traversal.

## Phase 3 — Player

- [x] Add an original 3D player and animated NPC variants.
- [x] Add sprinting, stamina, jumping and local stamina persistence.
- [ ] Add character animation, customization, inventory and progression.
- [ ] Add health, stamina, hunger, thirst and persistence.

## Phase 4 — Vehicles

- [x] Add one drivable car with entry, exit, steering, collision and local persistence.
- [x] Add a hand-authored motorcycle as a parked scenery asset.
- [ ] Implement vehicle physics, entry, driving, damage and ownership.
- [x] Add moving Mumbai traffic with multiple vehicle bodies and paint choices.
- [ ] Add garages and vehicle shops.

## Phase 5 — Population

- [x] Add 24 textured NPC models, clothing palettes, idle, walking and running motion.
- [x] Add basic role-based conversations and walking police patrols.
- [x] Add lightweight road traffic and police vehicles.
- [ ] Add modular NPCs, navigation, schedules and conversations.
- [ ] Add traffic and population simulation levels.

## Phase 6 — Buildings and interactions

- [ ] Add interiors, interaction prompts and functional businesses.

## Phase 7 — Economy and jobs

- [x] Add a persistent credit balance and traffic citations.
- [ ] Add wallet, banking, purchases, jobs and property ownership.

## Phase 8 — Phone and navigation

- [ ] Add phone apps, Hindi and English localization and notifications.
- [ ] Add a road-following map and waypoint navigation.

## Phase 9 — Police and interactions

- [x] Add unarmed patrols and proximity-based speeding citations.
- [ ] Design and test the fictional police response and consequences.

## Phase 10 — Missions and encounters

- [ ] Add objectives, rewards, contextual encounters and cooldowns.

## Phase 11 — Wildlife and abilities

- [ ] Add habitat-aware animals, animation and optional abilities.

## Phase 12 — World expansion

- [x] Add initial villages, forest, desert, water and bridge regions.
- [x] Add a fictional cyber city and an unarmed military base environment.
- [ ] Add districts, villages, forests, rivers, bridges and airports.

## Phase 13 — Polish

- [ ] Replace prototype assets, add audio and improve interface and feedback.

## Phase 14 — Optimization and QA

- [ ] Profile CPU, GPU, memory, battery and thermals on target devices.
- [ ] Run regression, save recovery and long-session tests.

## Phase 15 — Release

- [ ] Configure release signing and distribution.
- [ ] Verify release APK and AAB on physical devices.

## Recent completed work

- [x] Adaptive resolution, packed runtime meshes and bounded crowd caching.
- [x] Coastal city, bridges and region travel.
- [x] Vehicle switching and saved vehicle positions.
- [x] Smoothed movement, shared enterable interiors, work and supplies.
- [x] Surface textures, day and night lighting and rain.

## Map and preview update

- [x] Add the tiled Miami OpenStreetMap region and traffic routes.
- [x] Add offline map, scene, model and feature-status previews.

## Interactive street update

- [x] Add Miami sidewalks, road markings and mapped-junction crosswalks.
- [x] Smooth traffic turnarounds and add riders to moving motorcycles.
- [x] Improve pedestrian movement and prevent player overlap with pedestrians.
- [x] Add keyboard movement, camera and interaction controls alongside touch controls.
- [ ] Verify movement, frame rate and memory on a physical Android device.
- [ ] Add intersection routing, traffic signals and pedestrian navigation across streets.
- [ ] Expand unique building interiors and surface materials.
