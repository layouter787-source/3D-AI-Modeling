# AI Modeling 3D — Native Engine

This branch is a clean, independent foundation for a native Android 3D modeling application.
It starts from an orphan Git root and does not derive from the repository's previous application
prototype. The engine is written in original C++17; Android host integration is Kotlin + JNI.

## Current implementation

- Portable C++ engine library and CMake host tests.
- 3D math, entity handles, scene hierarchy and transforms.
- Triangle mesh validation, bounds, normal reconstruction and procedural primitives.
- Engine lifecycle and fixed-step frame accumulator.
- Typed resource pool, reversible edit-command history and renderer backend contract.
- Versioned A3D project metadata/archive with validated relative asset references.
- Bounded native input queue and orbit camera.
- Android app shell in landscape with Kotlin Activity, JNI bridge and an OpenGL ES 3 renderer.
- First Android viewport smoke scene: one generated cube, one-finger orbit, two-finger pan and pinch zoom.
- GitHub Actions workflows for host C++ tests and Android debug APK assembly.

## Host development

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build --output-on-failure

## Android development

Open the android/ directory as a Gradle Android project. The root CMake project is used
as the native engine source. The Android CI workflow installs the stable API 36 SDK, NDK and
CMake toolchain, then assembles a debug APK.

## Research and licensing boundary

Godot's architecture and source were studied to understand subsystem boundaries. The application
does not embed, link or copy Godot source. Its engine code and public APIs are authored for this
project. Android integration uses the documented NDK, CMake and JNI toolchain.

## Not complete yet

The current APK target is an integration shell, not a complete modeling app. It does not yet
include mesh editing tools, scene hierarchy UI, material inspector, project browser, full scene
serialization, asset import/export, PBR materials, physics, animation, Vulkan backend, Tripo API,
programming AI, subscription services or cloud synchronization.
