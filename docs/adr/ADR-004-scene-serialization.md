# ADR-004: Scene serialization format

Status: accepted (scene format v1). The wider `.a3d` project package layout is still open.

## Context
The project archive (`A3DPRJ01`) is a binary envelope with checksum and atomic write, but it stores no
scene data. The master spec suggests `Main.scene.json` inside the package, while recommending that one
strategy be chosen and documented.

## Decision
Scenes are stored as a versioned binary envelope (`A3DSCN01`) that reuses the same header layout, checksum
and atomic-write behaviour as the project archive, through the shared `a3d::io` codec.

## Rationale
- Reuses an already tested envelope; no JSON parser dependency, which keeps APK size and licensing risk down.
- Exact float round-trip (bit patterns) and deterministic output (save-load-save is byte-identical).
- Parsing hostile input is simple to bound: every count is checked against the remaining payload.

## Consequences
- Scenes are not human-diffable. A JSON export/debug dump can be added later without changing this format.
- The project archive still uses its own private codec copy; migrating it to `a3d::io` is a separate refactor.
- Scene embedding into the `.a3d` package (manifest, per-scene files) is a later step.
