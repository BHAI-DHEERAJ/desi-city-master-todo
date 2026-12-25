# Known issues and verification

- Android installation, touch controls and visual quality still need physical-device testing.
- The Mumbai coast, building shapes and road surfaces are approximations. The map lacks surveyed elevation. Enterable buildings share one interior.
- The fictional regions repeat layouts. The base contains unarmed staff and no military gameplay.
- Parked and moving vehicles can be entered, but traffic uses simple paths. The requested Alto, Scorpio, Defender, Fortuner, Porsche, Splendor and Activa still need matching licensed models.
- World generation and individual asset uploads remain synchronous. Adaptive resolution and a bounded crowd cache reduce memory pressure. Device profiling remains necessary.
- NPCs follow simple deterministic paths and do not yet have full navigation or schedules. Limb motion is procedural and can look imperfect on poses with crossed arms or long clothing.
- Traffic reverses at path ends and does not yet obey intersections or signals. Traffic can overlap stationary characters.
- The Windows desktop build is not implemented.

Record reproducible failures here with device, Android version and steps.
