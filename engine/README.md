# Engine module

The public C++ API lives under include/a3d. Runtime implementation lives under src.
The module is independent of Android and graphics APIs so it can be compiled and tested on a desktop host.

Geometry provides validated indexed triangle meshes, axis-aligned bounds, normal reconstruction,
and primitive generators for cubes, planes, UV spheres, cylinders and cones.
