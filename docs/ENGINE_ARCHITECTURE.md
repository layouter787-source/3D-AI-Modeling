# Engine architecture — AI Modeling 3D

## Layering and ownership

- Core: result/error values, generational handles and resource pools. No Android or graphics API dependencies.
- Math: vectors, quaternions and column-major matrices.
- Input: typed pointer, scroll and key events enter a bounded thread-safe queue. Platform coordinates remain raw screen pixels until the viewport adapter maps them.
- Camera: editor orbit/pan/zoom behavior and view/projection matrices, independent from Android gesture recognizers.
- Geometry: indexed triangle mesh data, validation, bounds, normal reconstruction and procedural primitives.
- Scene: entity identity, component data, parent/child relationships and world transforms.
- Editor: reversible edit-command history. The UI submits commands; it does not mutate mesh buffers directly.
- Projects: versioned .a3d project metadata and asset-catalog archive. Current v1 is not full scene serialization.
- Rendering: a backend contract that accepts frame packets and mesh uploads. Vulkan and OpenGL ES implementations belong in separate platform driver modules.
- Runtime: lifecycle and bounded fixed-step scheduling. Physics and animation systems will register with this layer later.
- Android application: Kotlin UI and JNI adapter. It calls public engine APIs rather than owning geometry or scene state.

## Data flow

Android MotionEvent/KeyEvent -> InputQueue -> viewport/editor tools -> Scene/Geometry -> RenderFramePacket -> RenderDevice backend.
AI tools follow the same route: the model proposes a typed editor action, validation runs in the engine, and the action enters CommandHistory. AI output must not write arbitrary memory or mutate mesh storage directly.

## Rules

1. Core and scene modules never include Vulkan, GLES, Android or UI headers.
2. All resource handles carry a generation; stale handles fail safely after slot reuse.
3. Input queues are bounded; overflow is reported rather than silently dropping an unknown number of events.
4. Platform adapters preserve event timestamps and screen-pixel coordinates, and explicitly convert coordinates at the viewport boundary.
5. Commands own their apply/undo behavior. A failed command must leave the document unchanged.
6. A renderer backend owns GPU resources; the scene owns CPU-side authoring data.
7. Worker threads may decode assets, but resource-pool and scene mutations are published to the engine thread.
8. Project serialization must be versioned and reject unsupported or malformed files.
9. Project asset paths are validated as relative references; a future loader must resolve them under the selected project root.
10. The v1 archive checksum detects accidental corruption only; it is not a security/authenticity mechanism.

## Research reference

Godot's official architecture and input documentation informed the subsystem boundaries and event model only. AI Modeling 3D's API, queue, camera and source implementation are independently authored.
