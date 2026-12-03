# ADR-003: Coordinate and matrix conventions

Status: accepted (documents what the code already does, covered by tests).

- World space: right-handed, +Y up.
- Camera: looks down -Z in view space. `OrbitCamera::view_matrix` builds a standard look-at; yaw 0 places the
  camera on +Z looking at the target.
- Matrices: `Mat4` is column-major (`values[column * 4 + row]`) and used with column vectors, so `M * v`
  and composition reads right to left. Memory layout is directly uploadable to OpenGL.
- Transform: local matrix is `T * R * S`. A world matrix is parent world times child local.
- Rotation: unit quaternion stored as x, y, z, w. `Quaternion::from_euler_xyz` applies X first, then Y, then Z
  (extrinsic), i.e. `qz * qy * qx`. Angles are radians in the engine and degrees only at the camera API.
- Projection: OpenGL style perspective, clip depth in [-1, 1]. A Vulkan backend must adapt (depth [0, 1], flipped Y)
  inside the backend, not in engine code.
- Screen space: pixels, origin top-left, +Y down. `screen_ray` and `project_to_screen` do the conversion.
- Precision: 32-bit floats for storage. Inversion and unprojection compute in double internally.

## Consequences
- Importers for formats with other conventions (for example glTF is right-handed +Y up, which matches) must
  convert at import time and document it.
