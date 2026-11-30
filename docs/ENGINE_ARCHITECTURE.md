# Engine architecture — AI Modeling 3D

## Layering and ownership

- Core: result/error values, generational handles and resource pools. No Android or graphics API dependencies.
- Math: vectors, quaternions and column-major matrices.
- Geometry: indexed triangle mesh data, validation, bounds, normal reconstruction and procedural primitives.
- Scene: entity identity, component data, parent/child relationships and world transforms.
- Editor: reversible edit-command history. The UI submits commands; it does not mutate mesh buffers directly.
- Projects: versioned .a3d project metadata and asset-catalog archive. Current v1 is not full scene serialization.
- Rendering: a backend contract that accepts frame packets and mesh uploads. Vulkan and OpenGL ES implementations belong in separate platform driver modules.
- Runtime: lifecycle and bounded fixed-step scheduling. Physics and animation systems will register with this layer later.
- Android application: Kotlin UI and JNI adapter. It must call public engine APIs rather than own geometry or scene state.

## Data flow

Android UI -> Editor command -> Scene/Geometry -> Render frame packet -> RenderDevice backend.
AI tools follow the same route: the model proposes a typed editor action, validation runs in the engine, and the action enters CommandHistory. AI output must not write arbitrary memory or mutate mesh storage directly.

## Rules

1. Core and scene modules never include Vulkan, GLES, Android or UI headers.
2. All resource handles carry a generation; stale handles fail safely after slot reuse.
3. Commands own their apply/undo behavior. A failed command must leave the document unchanged.
4. A renderer backend owns GPU resources; the scene owns CPU-side authoring data.
5. Worker threads may decode assets, but resource-pool and scene mutations are published to the engine thread.
6. Project serialization must be versioned and reject unsupported or malformed files.
7. Project asset paths are validated as relative references; a future loader must resolve them under the selected project root.
8. The v1 archive checksum detects accidental corruption only; it is not a security/authenticity mechanism.

## Research reference

Godot's official architecture documentation describes a similar separation of core, scene, server subsystems, platform drivers and main lifecycle. AI Modeling 3D uses this as a systems-design reference only; all source files in this branch are authored independently.
