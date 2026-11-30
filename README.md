# AI Modeling 3D — Engine Core

This branch is the independent foundation of a native 3D engine for Android. The engine is authored in C++17 and remains portable: its core library and tests compile on a desktop host without Android, OpenGL, Vulkan or third-party runtime dependencies.

## Implemented foundation

- C++17 static library exposed as A3D::Engine through CMake.
- Explicit Result and EngineError values for recoverable failures.
- Vector, quaternion and column-major 4x4 matrix mathematics.
- Generation-checked entity handles that reject stale references.
- Scene hierarchy with cycle prevention and world-transform evaluation.
- Mesh-renderer, camera and light component data contracts.
- Indexed triangle meshes with validation, normal reconstruction and axis-aligned bounds.
- Primitive generators for cube, plane, UV sphere, cylinder and cone.
- Typed resource pool, editor command history, and a backend-neutral render-device contract.
- Engine lifecycle and bounded fixed-step frame accumulator.
- Host-side tests for math, scene safety, geometry, resources, history, renderer contract and lifecycle.

## Build and test

Run cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
Then cmake --build build --config Release
Then ctest --test-dir build --output-on-failure

## Design references

The architecture is informed by the Godot Engine's published separation between core facilities, scene organization, subsystem servers, platform drivers and engine lifecycle. Godot is a systems-design reference only: this branch does not embed or link against Godot and does not copy its source code. All AI Modeling 3D APIs and implementations here are original.

## Scope

This is an engine foundation, not a finished renderer or a complete editor. Material graphs, scene serialization, input routing, asynchronous asset loading, physics, animation, concrete GPU drivers, and Android JNI integration remain explicit next modules.
