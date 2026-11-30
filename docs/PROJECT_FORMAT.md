# AI Modeling 3D project format (.a3d)

## Version 1 scope

The first archive version stores the document name, project settings and a catalogue of assets.
It does not store entity hierarchy, mesh vertex/index buffers, material graphs, textures, animation,
physics state or editor layout. Those need explicit versioned records before they can be treated as
persistent project data.

## Binary envelope

All integers are little-endian. The fixed header contains:

1. Eight-byte magic: A3DPRJ01.
2. 32-bit format version (1).
3. 64-bit payload byte length.
4. 32-bit FNV-1a checksum of the payload.

The payload contains a length-prefixed UTF-8 project name, frames-per-second, a 32-bit float bit
pattern for meters-per-unit, an asset count, then asset records containing a 64-bit stable ID,
one-byte asset kind, and a length-prefixed relative path.

## Validation

- Archive maximum size: 256 MiB.
- Asset catalogue maximum: 100,000 records.
- String maximum: 4,096 bytes.
- Asset IDs and asset paths are unique within a document.
- Asset paths must be relative and cannot include parent traversal, root components, backslashes,
  drive separators, or NUL characters.
- Asset kinds, project settings, payload lengths, file version and checksum are validated on load.
- The writer uses a sibling temporary file and renames it to the destination after a complete write.

FNV-1a is intended only to detect accidental corruption. It is not cryptographic authentication,
encryption, or protection against a deliberately modified archive. Untrusted project files still
need normal parser limits and validation; do not trust paths without resolving them against the
chosen project root and checking the resolved location.

## Future format evolution

Future versions should add explicit scene/entity records, component payloads, mesh and texture asset
chunks, material graphs, importer metadata, thumbnails, and migration routines. Do not change the
meaning of version 1 fields in place; introduce a new version and a controlled migration path.
