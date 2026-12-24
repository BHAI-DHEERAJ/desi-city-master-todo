# DESI CITY — The Open World

Created by Dheeraj.

This repository starts the custom Android C++ engine with a renderer-first
vertical slice. It uses NativeActivity, EGL and OpenGL ES 3.0. No game engine
or rendering framework is included.

## Current slice

- A streamed 5 × 5 cell city scene with roads, sidewalks, buildings and lamps
- Textured, lit and instanced meshes, frustum culling and directional shadows
- OBJ mesh loading and original generated textures
- Third-person camera, two-finger movement and look controls, and pause/resume
- Building collision and host tests for the world, frustum and OBJ loader
- GitHub Actions development APK packaging for ARM64

The character and most buildings are procedural prototypes. The wider game
systems and production art remain on the roadmap.

## Build and play

See [BUILD_ANDROID.md](BUILD_ANDROID.md) for tool versions and commands.
Download the **desi-city-arm64-debug** artifact from a successful
[Android build](https://github.com/BHAI-DHEERAJ/desi-city-master-todo/actions).
Install it on an ARM64 Android device running Android 8.0 or newer with
OpenGL ES 3.0 support.

Use the left joystick to move. Drag the right side to rotate the camera.
Tap the upper-right pause icon to pause or resume.

## Project documents

- [IMPORTANT-README.md](IMPORTANT-README.md) contains the supplied custom-engine brief.
  Its requirements take precedence over the older Unreal instructions in the
  original master brief, which is retained in the repository.
- [ARCHITECTURE.md](ARCHITECTURE.md) describes the implementation and boundaries.
- [MASTER_TODO.md](MASTER_TODO.md) tracks the milestones.
- [BUGS.md](BUGS.md) records known limitations and unverified behavior.
- [ASSET_LICENSES.md](ASSET_LICENSES.md) tracks asset provenance.
- [CHANGELOG.md](CHANGELOG.md) records changes.
