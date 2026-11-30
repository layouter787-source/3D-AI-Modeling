# Scene format (A3DSCN01, version 1)

Envelope: 8-byte magic `A3DSCN01`, u32 version (1), u64 payload size, u32 FNV-1a checksum, payload.
Little-endian. FNV-1a detects accidental corruption only; it is not authentication.

Payload: scene name (length-prefixed UTF-8), u32 entity count, then one record per live entity in slot order:

1. name; position (3 f32); rotation quaternion xyzw (4 f32); scale (3 f32)
2. u8 component flags: bit0 mesh renderer, bit1 camera, bit2 light (other bits rejected)
3. u32 child count, then child indices (positions in this file)
4. components in flag order: mesh (u64 mesh asset, u64 material asset, u8 visible), camera (fov, near, far, u8 primary),
   light (u8 type, color 3 f32, intensity, range)

Entity handles are not stored. A loaded scene gets fresh dense handles; parents are implied by child lists,
and child order is preserved.

## Validation on load
Everything is parsed into a staging area first; the result is built only when all checks pass.
- Limits: 1,000,000 entities, 256 MiB payload, 4,096-byte strings. Entity count must fit in the remaining payload.
- Transforms must be finite and rotations near unit length (0.99 to 1.01).
- Child indices in range, not self, at most one parent per entity; cycles rejected by `Scene::set_parent`.
- Camera and light values pass through the same setters the editor uses.
- Unknown flags, trailing bytes, bad magic, version or checksum are rejected.

## Not stored yet
Mesh geometry, materials, textures, editor metadata, selection, and the package layout from the spec
(`manifest.json`, `scenes/`, `assets/`). Meshes are referenced only by asset ID.
