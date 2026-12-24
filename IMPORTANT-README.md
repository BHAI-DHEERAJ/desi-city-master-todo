IMPORTANT: CHANGE OF ARCHITECTURE.

Forget every previous instruction mentioning Unreal Engine, Unity, Godot, O3DE or any other game engine.

I DO NOT WANT A GAME ENGINE.

I WANT A CUSTOM 3D GAME ENGINE WRITTEN FROM SCRATCH.

### 1. STRICT TECHNOLOGY REQUIREMENTS

- C++17 or newer.
- Android NDK.
- Android NativeActivity.
- OpenGL ES 3.0 for rendering.
- EGL for graphics context.
- Custom C++ game engine.
- Custom C++ physics and collision systems.
- CMake for native compilation.
- Gradle for Android APK packaging.
- GitHub Actions for CI/CD.

### 2. STRICTLY FORBIDDEN

Do not use:
- Unreal Engine.
- Unity.
- Godot.
- O3DE.
- Any prebuilt game engine.
- SDL.
- Raylib.
- OGRE.
- Any other third-party game framework or rendering engine.
- WebView or HTML/JavaScript as the game's rendering system.

Do not substitute an existing engine under another name.

Use native Android platform APIs and implement the game systems ourselves.

Do not require custom Java or Kotlin game logic. Prefer a native C++ NativeActivity application.

Build tools such as Android SDK, NDK, CMake and Gradle are allowed. They are not game engines.

Avoid third-party runtime libraries unless absolutely necessary and explicitly approved.

### 3. BUILD OUR OWN ENGINE

Create modular custom C++ systems:

- Core engine and application lifecycle.
- Rendering engine.
- Mesh rendering.
- Texture loading.
- Materials and shaders.
- Lighting.
- Camera.
- 3D mathematics.
- World and terrain system.
- Map and world streaming.
- Collision detection.
- Physics.
- Vehicle physics.
- Character controller.
- Animation system.
- NPC AI.
- Navigation.
- Traffic.
- Animal AI.
- Interaction system.
- Audio.
- Input.
- Touchscreen controls.
- UI rendering.
- Mission system.
- Economy.
- Inventory.
- Save/load.
- Asset management.
- Performance profiling.

All systems must have real implementations.

### 4. GRAPHICS ENGINE

Implement:
- OpenGL ES 3.0 renderer.
- EGL initialization.
- Shader system.
- Mesh buffers.
- Texture loading.
- Material system.
- Directional and point lighting.
- Camera perspective.
- Frustum culling.
- LOD.
- Instanced rendering.
- Shadow techniques compatible with mobile GPUs.
- Terrain rendering.
- Environment rendering.
- Animated 3D characters.

Keep the renderer modular so advanced rendering features can be added later.

### 5. OPEN-WORLD ENGINE

The ultimate game specification remains DESI CITY.

Build the large Indian open world described in my previous master brief.

The architecture must support:
- Large streamed maps.
- Roads and highways.
- Skyscrapers.
- Houses.
- Hospitals.
- Police stations.
- Banks.
- Army bases.
- Shops.
- Bridges.
- Airports.
- Forests.
- Rivers.
- Vehicles.
- Unique NPC models.
- Animals.
- Advertisements.
- Random encounters.
- Missions.
- Jobs.
- Businesses.
- Player properties.

Use world chunks and streaming instead of loading everything simultaneously.

### 6. PERFORMANCE

This is an Android game.

Prioritize:
- ARM64 Android.
- Efficient OpenGL ES rendering.
- Low draw calls.
- LOD.
- Frustum culling.
- Instancing.
- Texture compression.
- Mesh compression.
- Asynchronous asset loading.
- Object pooling.
- NPC simulation levels.
- Efficient traffic.
- Memory budgets.
- GPU profiling.
- CPU profiling.
- Thermal performance.

The game must be designed for mobile hardware from the beginning.

### 7. SOURCE CODE AND ASSETS

Keep all game source code and required game assets in the GitHub repository.

Organize the project clearly:

- src/
- include/
- assets/
- shaders/
- textures/
- models/
- animations/
- audio/
- android/
- tests/
- tools/
- .github/workflows/

Create a proper asset pipeline.

Use real 3D models, textures, animations and audio. Procedural placeholder geometry is acceptable only during early prototyping.

### 8. GITHUB ACTIONS — APK BUILD

The final application must be built through GitHub Actions.

Use:

1. Repository checkout.
2. Android SDK setup.
3. Android NDK setup.
4. Java/JDK setup for Gradle.
5. CMake native compilation.
6. Gradle APK packaging.
7. Automated tests.
8. APK artifact upload.

Create:
`.github/workflows/android-build.yml`

Run CI on pushes, pull requests and manual workflow dispatch.

The GitHub Actions runner must build the project from the checked-in source and assets. Do not depend on Unreal, Unity or an installed game engine on the runner.

Produce a development APK during early milestones and a signed release APK at the final release stage.

### 9. DEVELOPMENT PROCESS

Do not attempt the entire game at once.

FIRST BUILD A CUSTOM ENGINE VERTICAL SLICE:

- [ ] Native C++ Android application starts.
- [ ] EGL context initializes.
- [ ] OpenGL ES 3.0 renderer works.
- [ ] Render a real 3D environment.
- [ ] Implement a third-person camera.
- [ ] Implement player movement.
- [ ] Implement touch joystick.
- [ ] Implement camera touch controls.
- [ ] Implement basic collision.
- [ ] Render several buildings and roads.
- [ ] Implement pause and resume.
- [ ] Implement basic asset loading.
- [ ] Package APK through GitHub Actions.
- [ ] Install and test on a real Android phone.

Once this works, expand the engine and game incrementally.

### 10. ABSOLUTE RULES

- I want actual C++ source code.
- No game engine dependency.
- No fake systems.
- No fake 3D.
- No dead buttons.
- No pretending a feature works.
- Do not generate a huge amount of untested code.
- Compile and test each milestone.
- Maintain MASTER_TODO.md.
- Maintain BUGS.md.
- Maintain ARCHITECTURE.md.
- Preserve previously working code.
- Do not claim zero bugs without extensive testing.
- Produce actual GitHub Actions build artifacts.

### START NOW

Inspect the existing workspace and begin building the native Android C++ project.

Do not return another architecture proposal.

Start creating actual source files, the custom renderer, the Android application structure and the CI workflow.

I want the first playable Android APK built from our own C++ engine.

PROJECT: DESI CITY
CREATED BY: DHEERAJ