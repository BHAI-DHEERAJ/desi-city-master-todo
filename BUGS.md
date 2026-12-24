# Known issues and verification

The [first successful Android build](https://github.com/BHAI-DHEERAJ/desi-city-master-todo/actions/runs/51594254656)
passed host tests and produced an ARM64 debug APK. Its native library, shaders,
model and textures were verified in the package.

- Android device installation and touch behavior still require physical-device testing.
- The city still repeats some layouts and uses procedural commercial buildings.
- One car is drivable. Other cars are scenery and houses do not have interiors yet.
- The shadow map follows the player and may shimmer while moving.
- The single local light changes at cell boundaries and can visibly pop.
- Streaming is synchronous. Loading and memory budgets have not been profiled.
- No device GPU or thermal measurements have been recorded.

Record reproducible failures here with device, Android version and steps.
