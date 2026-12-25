# DESI CITY — The Open World

Created by Dheeraj.

A custom C++17 game prototype using Android NativeActivity, EGL and OpenGL ES 3.0. The renderer, world streaming, collision and gameplay code are in this repository.

## Visual previews

See [world previews](docs/PREVIEWS.md) for the Miami map, a 3D street illustration, a model gallery and feature status. The images are generated offline from game assets.

## Explore

The pause menu includes a streamed Miami region covering 9.216 × 9.216 km of land and water. It contains 31,477 building footprints, 92,441 road segments, 3,081 bridge segments and 1,351 traffic routes. See [Miami map details](maps/osm/miami/README.md).

The starting area uses OpenStreetMap data from Mumbai around the Worli waterfront and the Rajiv Gandhi Sea Link. The streamed extract covers roughly 3 × 3.3 km. It includes roads, bridge segments, building footprints, parks and water. Buildings and coastlines are approximations for this prototype.

Additional map phases provide a desert, forest, cyber city, village, base and an original coastal city with waterfront bridges. See [map documentation](maps/README.md) for coordinates and limitations.

Tap the pause icon to choose a region. Use the left joystick to move and drag the right side to look. Near a parked or moving vehicle, tap the steering-wheel icon to enter. Steer and accelerate with the joystick, then slow down before exiting. Moved vehicles are saved. Near a building entrance, tap ENTER for a shared interior with work and supply purchases.

With a keyboard connected, use WASD or the arrow keys to move and drive, Q and R to turn the camera, E to enter or exit a vehicle, F to talk, I to enter or exit a building, Space to jump, Shift to toggle running and P to pause.

Miami streets include generated sidewalks, lane markings and crosswalks at suitable mapped junctions. Pedestrians walk along street edges and moving motorcycles carry riders. Traffic uses simplified routes and rounded turnarounds. Intersection routing and traffic signals remain on the roadmap.

## Models and rendering

The scene uses imported, attributed 3D character and vehicle meshes, plus editable house, tree and terrain meshes. The starter car uses the BMW model. Other parked vehicles include a hatchback, Range Rover, Lamborghini-shaped sports car, Ferrari F40, Toyota Hilux, motorcycle and scooters. Model names and licenses are recorded in [ASSET_LICENSES.md](ASSET_LICENSES.md) and each source folder.

The city now includes 24 textured NPC models, five clothing palettes for civilians, walking and running animation, police patrols and role-based conversations. Mumbai traffic uses eight vehicle bodies and nine paint choices. See [NPCs and traffic](docs/NPC_TRAFFIC.md) and the [NPC roster preview](docs/npc-roster.png).

The requested Alto, Scorpio, Defender, Fortuner, Porsche, Splendor and Activa are not yet individually represented by verified matching models. Traffic follows simple routes. Interiors currently share one layout. Full simulation remains on the roadmap.

Adaptive rendering, a bounded crowd cache, packed meshes, shared surface detail, day and night lighting and periodic rain reduce rendering pressure and improve the scene. Physical-device testing is still needed to confirm the reported crash is resolved.

## Build and play

See [BUILD_ANDROID.md](BUILD_ANDROID.md) for tool versions and commands. Download the **desi-city-arm64-debug** artifact from a successful [Android build](https://github.com/BHAI-DHEERAJ/desi-city-master-todo/actions). Install it on an ARM64 Android device running Android 8.0 or newer with OpenGL ES 3.0 support. A Windows desktop executable is not currently provided.

## Project files

- [IMPORTANT-README.md](IMPORTANT-README.md) preserves the supplied custom-engine brief.
- [MASTER_TODO.md](MASTER_TODO.md) tracks the milestones.
- [ARCHITECTURE.md](ARCHITECTURE.md) describes the implementation.
- [models/README.md](models/README.md) explains the model sources.
- [maps/README.md](maps/README.md) describes phases and the OSM extract.
- [docs/NPC_TRAFFIC.md](docs/NPC_TRAFFIC.md) describes the NPCs, traffic and controls.
- [BUGS.md](BUGS.md) records current limitations.
- [CHANGELOG.md](CHANGELOG.md) records changes.

The supplied [vision image](docs/concept-art/desi-city-vision.png) is concept art. It shows the intended game and does not depict the current build.

## Validation

Run `python tools/check_assets.py`, `python tools/check_crowd.py`, `python tools/check_city.py` and `python tools/generate_textures.py --check`. Host tests use CMake and CTest as described in the build guide. GitHub Actions also compiles the Android APK.

Map data © OpenStreetMap contributors, available under the [ODbL](https://www.openstreetmap.org/copyright). Model credits and license links are in [ASSET_LICENSES.md](ASSET_LICENSES.md).
