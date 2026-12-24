# Android build

## Requirements

Use JDK 17, Gradle 8.9, Android SDK Platform 35, Build Tools 35.0.0,
NDK 27.0.12077973 and SDK CMake 3.22.1. The APK targets ARM64 and requires
Android API 26 or newer and OpenGL ES 3.0.

Install the SDK packages with the Android SDK manager, then ensure
`ANDROID_HOME` points to the SDK. Gradle can also locate it through
`android/local.properties` using `sdk.dir`. Keep that local file untracked.
The project uses an installed Gradle distribution.

## Build

From the repository root, run

```sh
python tools/generate_textures.py --check
gradle -p android :app:assembleDebug
```

The APK is written to `android/app/build/outputs/apk/debug/`.
Install it with `adb install -r <path-to-apk>`. Start DESI CITY from the
device launcher and verify movement, camera dragging, pause/resume and
background/foreground transitions.

## Host tests

```sh
cmake -S . -B build-host -DCMAKE_BUILD_TYPE=Debug
cmake --build build-host --parallel
ctest --test-dir build-host --output-on-failure
```

## GitHub Actions

The Android build workflow runs on pushes, pull requests and manual dispatch.
It validates the textures, builds and tests the host core, installs the
Android toolchain and packages the debug APK. The APK is uploaded as
`desi-city-arm64-debug`.

Release signing and AAB distribution are not configured yet. Configure
protected signing material outside the repository when preparing a release.
