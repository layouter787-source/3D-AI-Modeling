# AI Modeling 3D — Engine Core

This branch is the independent foundation of a native 3D engine for Android. The engine is authored in C++17 and is intentionally portable: the core library and its tests compile on a desktop host without Android, OpenGL, Vulkan, or third-party runtime dependencies.

## Initial architecture

- Application and Android adapter (Kotlin + JNI): integration layer, added after the portable core.
- Engine runtime: lifecycle and bounded frame clock.
- Scene and component model: generation-safe entities, hierarchy and transforms.
- Core math and handles: vectors, quaternions, matrices and stable identifiers.
- Rendering, assets and physics: independent subsystems to be added behind interfaces.
- Platform and GPU drivers: Android NDK, Vulkan and OpenGL ES integration layer.

Scene data is independent from graphics API calls. This allows editor tools, importers and simulation to use the same scene model without depending on a particular GPU backend.

## Implemented in this foundation

- C++17 static library with a public A3D::Engine CMake target.
- Explicit result and error values for recoverable engine operations.
- Vector, quaternion and column-major 4x4 matrix mathematics.
- Generation-checked entity handles that reject stale references.
- Scene hierarchy with cycle prevention and world-transform evaluation.
- Initial mesh-renderer, camera and light component data contracts.
- Engine lifecycle and bounded fixed-step frame accumulator.
- Host-side tests for math, hierarchy, handle safety and lifecycle transitions.

## Build and test

Run: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
Then: cmake --build build --config Release
Then: ctest --test-dir build --output-on-failure

## Design references

The architecture is informed by the Godot Engine's published separation between core facilities, scene organization, subsystem servers, platform drivers and engine lifecycle. This repository does not embed Godot, link against it, or copy its source files. The APIs and implementation here are original to AI Modeling 3D.

## Scope boundary

This is the first engine foundation, not a finished renderer or a complete 3D editor. GPU resource management, mesh storage and topology, material graphs, scene serialization, input routing, asynchronous asset loading, undo and redo, physics, animation, and Android JNI integration remain explicit next modules rather than placeholder implementations.
