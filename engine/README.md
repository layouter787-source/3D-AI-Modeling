# Engine module

The public C++ API lives under include/a3d. Runtime implementation lives under src.
The module is independent of Android and graphics APIs so it can be compiled and tested on a desktop host.

Implemented: result/error handling, generational entity and resource handles, scene hierarchy,
math, indexed triangle meshes, primitive generators, command history, a graphics-backend
interface, and engine lifecycle scheduling.
