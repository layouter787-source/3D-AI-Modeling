# AI Modeling 3D — Engine Core

This branch is the independent foundation of a native 3D engine for Android. The engine is authored in C++17 and is intentionally portable: the core library and its tests compile on a desktop host without Android, OpenGL, Vulkan, or third-party runtime dependencies.

## Initial architecture

Application / Android (Kotlin + JNI) -> Engine Runtime -> Scene and Component Model -> Core Math and Handles -> Rendering / Assets / Physics -> Platform and GPU Drivers (Android NDK / Vulkan / GLES).

Scene data remains independent from graphics API calls. The same scene model can be used by editor tools, importers, simulation and future render backends.

## Implemented in this foundation

- C++17 static library with a public A3D::Engine CMake target.
- Explicit result/error values for recoverable engine operations.
- Vector, quaternion and column-major 4x4 matrix mathematics.
- Generation-checked entity handles to reject stale references.
- Scene hierarchy with cycle prevention and world-transform evaluation.
- Mesh-renderer, camera and light component data contracts.
- Engine lifecycle and bounded fixed-step frame accumulator.
- Typed resource pool, editor command history, and backend-neutral render-device contract.
- Indexed triangle meshes with validation, normal reconstruction and bounds.
- Primitive generators for cubes, planes, UV spheres, cylinders and cones.
- Versioned .a3d project document with project settings and a validated relative asset catalog.
- Host-side tests for math, hierarchy, geometry, resource safety, command history, renderer contract, project archives and lifecycle.

## Build and test

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build --output-on-failure

## Godot research boundary

The architecture is informed by Godot's published separation between core facilities, scene organization, subsystem servers, platform drivers and engine lifecycle. Godot is a systems-design reference only: this branch does not embed or link against Godot and does not copy its source files. All AI Modeling 3D APIs and implementations here are original.

## Project format boundary

The current .a3d version 1 archive stores project metadata, basic settings and a relative asset catalog. It does not yet serialize the full scene graph, geometry payloads, materials or editor state. Its checksum detects accidental corruption; it is not a cryptographic signature or a security boundary.

## Scope boundary

This is an evolving engine foundation, not a finished renderer or a complete 3D editor. Concrete Vulkan/OpenGL ES drivers, GPU resource lifetime, materials and shaders, scene/entity serialization, input routing, asynchronous asset loading, physics, animation, import/export, and Android Kotlin/JNI integration remain to be implemented.
