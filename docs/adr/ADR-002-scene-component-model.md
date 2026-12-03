# ADR-002: Scene component model

Status: accepted for the current phase; revisit when the component set or entity count grows.

## Options
1. Classical entities with a fixed set of optional components (current).
2. A full ECS with component storage per type and queries.

## Decision
Keep option 1. `EntityData` holds name, transform, hierarchy links and `std::optional` mesh renderer, camera and
light components. Entities are addressed by generation-checked handles (`EntityId`).

## Rationale
- Few component types today, and the editor mostly touches one entity at a time.
- Hierarchy, undo and serialization are simpler to make correct with one record per entity.
- Handles already survive destroy and restore, which is what undo needs.

## Consequences
- Adding a component means editing `EntityData`, the serializer and the commands.
- Iterating one component type scans all entities. If profiling on large scenes shows this matters, migrate
  behind the existing `Scene` API; callers use handles and do not depend on the storage layout.
