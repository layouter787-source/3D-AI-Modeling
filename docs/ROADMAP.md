# Roadmap

A professional 3D and 2D engine is built in verifiable phases. A phase is done only when it has code, tests,
documentation and a measured result, never when a header exists. Status below is what is true today.

| Phase | Scope | Status |
| --- | --- | --- |
| 0 | Audit, ADRs, CI, sanitizers | Done (CI results must still be read on GitHub) |
| 1 | Core: handles, results, math, scene, scene serialization | Done, tested |
| 2 | Editor core: undo/redo commands, selection, picking, Move gizmo | Done, tested; Rotate and Scale gizmos open |
| 3 | Android editor UI wired to the engine | Built and type-checked; APK and device behavior not verified |
| 4 | Physics 3D: rigid bodies, collision, solver | First version done (see PHYSICS.md) |
| 5 | Physics integration: scene components, capsules, sleeping, joints | Open |
| 6 | 2D engine: sprites, tilemaps, 2D physics, animation, camera | Open |
| 7 | Animation 3D: skeleton, clips, sampling, skinning data | Open |
| 8 | Renderer: materials, PBR, shadows, render graph | Open, needs a GPU to verify |
| 9 | Assets: asset database, OBJ and glTF import, textures | Open |
| 10 | Project files on Android (SAF), autosave, recovery | Open |
| 11 | Audio, scripting, plugins | Open |
| 12 | Vulkan backend, desktop editor | Open |

## Order and why
Phases that can be proven on a desktop without a GPU come first (physics, 2D logic, animation, assets). Rendering
phases need a device or GPU for honest verification, so they are planned with a software or headless check where possible
and are not reported as done until seen running.

## Rule for every phase
Small commits, tests with measured values, known limits written down, and no claim of equivalence with another engine.
