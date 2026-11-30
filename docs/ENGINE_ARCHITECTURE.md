# Engine architecture — AI Modeling 3D

## Layering and ownership

- Core: result/error values, generational handles and resource pools. No Android or graphics API dependencies.
- Math: vectors, quaternions and column-major matrices.
- Geometry: indexed triangle mesh data, validation, bounds, normal reconstruction and procedural primitives.
- Scene: entity identity, component data, parent/child relationships and world transforms.
- Editor: reversible edit-command history. UI tools submit commands; they do not mutate mesh buffers directly.
- Rendering: a backend contract that accepts frame packets and mesh uploads. Vulkan and OpenGL ES implementations belong in separate platform driver modules.
- Runtime: lifecycle and bounded fixed-step scheduling. Physics and animation systems will register here later.
- Android application: Kotlin UI and JNI adapter. It calls public engine APIs rather than owning geometry or scene state.

## Data flow

Android UI -> Editor command -> Scene/Geometry -> Render frame packet -> RenderDevice backend.

AI tools follow the same route: a model proposes a typed editor action, validation runs in the engine, and the action enters CommandHistory. AI output must not write arbitrary memory or mutate mesh storage directly.

## Rules

1. Core and scene modules never include Vulkan, GLES, Android or UI headers.
2. Resource handles carry a generation; stale handles fail safely after slot reuse.
3. Commands own their apply/undo behavior. A failed command must leave the document unchanged.
4. A renderer backend owns GPU resources; the scene owns CPU-side authoring data.
5. Worker threads may decode assets, but resource-pool and scene mutations are published to the engine thread.
6. Project serialization must be versioned and reject unsupported or malformed files.

## Research reference

Godot's official architecture documentation describes a separation of core, scene, server subsystems, platform drivers and main lifecycle. AI Modeling 3D uses this as a systems-design reference only; all source files in this branch are authored independently.
