# AI Modeling 3D — Engine Core

This branch is the independent foundation of a native 3D engine for Android. The engine is authored in C++17 and is intentionally portable: the core library and its tests compile on a desktop host without Android, OpenGL, Vulkan, or third-party runtime dependencies.

## Architecture

Android/Kotlin input adapters -> bounded native input queue -> editor tools and camera controls -> scene/geometry -> render-device contract -> platform GPU driver.

The core owns scene data and math independently of the Android UI and graphics API. This lets the same document and viewport logic be tested on a desktop host.

## Implemented

- C++17 static library with a public A3D::Engine CMake target.
- Result/error handling, generation-safe entity/resource handles, and scene hierarchy.
- Vector, quaternion and column-major matrix mathematics.
- Mesh-renderer, camera and light component data contracts.
- Indexed triangle meshes, validation, normal reconstruction, bounds, and primitive generators.
- Typed resource pool, editor command history and a backend-neutral render-device interface.
- Project metadata and versioned .a3d archive with relative asset catalog.
- Typed pointer, scroll and keyboard events through a bounded thread-safe queue.
- Orbit viewport camera with pan, orbit, zoom, view and perspective matrices.
- Engine lifecycle and bounded fixed-step frame accumulator.
- Host-side CMake tests for core, project archive and interaction/camera behavior.

## Build and test

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build --output-on-failure

## Godot research boundary

The architecture is informed by Godot's published separation between core facilities, scene organization, subsystem servers, platform drivers and engine lifecycle. Godot is a systems-design reference only: this branch does not embed or link against Godot and does not copy its source files. All AI Modeling 3D APIs and implementations here are original.

## Project format boundary

The current .a3d version 1 archive stores project metadata, basic settings and a relative asset catalog. It does not yet serialize the full scene graph, geometry payloads, materials or editor state. Its checksum detects accidental corruption; it is not a cryptographic signature or a security boundary.

## Remaining work

Concrete Vulkan/OpenGL ES drivers, GPU resource lifetime, materials and shaders, full scene/entity serialization, input-to-editor gesture mapping, asynchronous asset loading, physics, animation, import/export, Android Kotlin/JNI integration and app UI are not yet implemented.
