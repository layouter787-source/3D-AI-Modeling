# Engine architecture — AI Modeling 3D

## Layering and ownership

- Core: errors, generation-safe handles, resource pools. No Android or graphics API dependencies.
- Math: vectors, quaternions, column-major matrices, rays, planes, intersection tests, matrix inversion and screen projection (conventions: ADR-003).
- Input: typed pointer, scroll and key events enter a bounded thread-safe queue. Platform coordinates remain screen pixels until the viewport adapter maps them.
- Camera: editor orbit/pan/zoom behavior and view/projection matrices, independent from Android gesture recognizers.
- Geometry: indexed triangle mesh data, validation, bounds, normal reconstruction and procedural primitives.
- Scene: entity identity, component data, parent/child relationships and world transforms.
- Editor: reversible edit-command history plus concrete scene commands (transform, rename, create, delete, reparent, grouped actions). Undo restores entities under their original handles. UI submits commands; it does not mutate mesh buffers directly.
- Editor session: portable editing state (selection, undoable add/delete/transform, click picking, draw list). Front ends such as the Android JNI layer only forward calls to it.
- Serialization: shared binary codec and the versioned scene format (see SCENE_FORMAT.md, ADR-004).
- Projects: versioned A3D project metadata and asset-catalog archive. Version 1 is not full scene serialization.
- Rendering: backend contract with frame packets and mesh uploads. Concrete Vulkan and OpenGL ES drivers are separate platform modules.
- Runtime: engine lifecycle and bounded fixed-step scheduling.
- Android app: Kotlin Activity/surface, JNI adapter and OpenGL ES 3 renderer. Android-specific code cannot leak into the portable library.

## Data flow

Android Activity / MotionEvent -> JNI viewport controls -> OrbitCamera -> Scene and geometry -> RenderFramePacket -> GLES backend.
The native InputQueue is implemented as a separate bounded event abstraction and tested independently; the current Android gesture adapter directly calls the orbit-camera bridge and is not yet wired through that queue.

AI tools must follow the same safe path as the editor: propose a typed action, validate it inside the engine, then enter the CommandHistory. AI output must never mutate arbitrary memory or mesh buffers directly.

## Rules

1. Core and scene modules never include Vulkan, GLES, Android or UI headers.
2. Resource handles carry generations; stale handles fail safely after slot reuse.
3. Input queues are bounded and report overflow instead of silently discarding events.
4. Platform adapters explicitly convert screen coordinates at the viewport boundary.
5. Commands own apply/undo behavior. A failed command must leave the document unchanged.
6. Renderer backends own GPU resources; the scene owns CPU-side authoring data.
7. Worker threads may decode assets, but scene/resource mutations publish to the engine thread.
8. Project serialization is versioned and rejects unsupported or malformed files.
9. Asset paths are relative references. A future loader must resolve them against the project root and check the resolved location.
10. The A3D v1 checksum detects accidental corruption only; it is not authentication.

## Research reference

Godot's official architecture and input documentation informed the subsystem boundaries and event model only. Android's official NDK documentation informs the Kotlin/JNI/CMake integration. AI Modeling 3D's code and public APIs are independently authored.
