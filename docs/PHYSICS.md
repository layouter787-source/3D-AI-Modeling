# Physics (3D rigid bodies)

Module `a3d::physics` (`engine/include/a3d/physics/physics_world.hpp`). Portable C++17, no dependencies, deterministic.
Units are meters, kilograms and seconds; conventions follow ADR-003.

## What it does
- Shapes: sphere, oriented box, static plane. Bodies are dynamic (mass > 0) or static (mass <= 0).
- Broadphase: sweep and prune on the X axis (checked against brute force in the tests). Planes pair with every dynamic body.
- Narrowphase: sphere-sphere, sphere-plane, sphere-box, box-plane (up to 8 vertex contacts), box-box by the separating
  axis test over 15 axes. Face contacts form a patch from the vertices that lie inside the other box; edge contacts
  produce one point at the closest points of the two edges.
- Solver: sequential impulses with accumulated, clamped normal and friction impulses (Coulomb, two tangents),
  restitution with a speed threshold, warm starting from the previous step by contact feature, and a separate
  position correction pass so overlap removal adds no kinetic energy. 20 iterations by default.
- Stepping: fixed timestep (1/60 s) with an accumulator and a cap on steps per update. Same inputs give bit-identical
  results (contacts are processed in a sorted order; there is no randomness).
- Queries: ray casts against spheres, boxes (oriented) and planes. Impulses at a world point.

## Measured behavior (from `tests/physics_tests.cpp`)
| Scenario | Result |
| --- | --- |
| Free fall, 1 s | Speed 9.81 m/s; height equals the integrator's exact value |
| Bounce, restitution 0.5 / 0.8 | Rises to 0.25 / 0.64 of the drop height (within 10% of the drop) |
| Sliding box, mu 0.5 and 0.8 | Stops within 0.3 m of the textbook v^2 / (2 mu g) |
| Sliding sphere | Ends rolling without slipping at 5/7 of the initial speed, as theory says |
| Equal elastic collision | Velocities exchange, momentum exact, energy within 5% |
| Box on ground, sphere on box | Come to rest at the right height with almost no velocity |
| Column of unit boxes, 1 cm gaps | Stable up to 6 boxes at 20 iterations; 8 boxes needs about 50 |
| 120 mixed bodies in a closed box | Finite, contained, deterministic |

## Known limits (not hidden)
- No sleeping: resting bodies still cost a full step. No joints or constraints between bodies.
- No continuous collision detection: a fast, small body can tunnel through a thin one. Keep speeds below
  about one body size per step, or raise the step rate.
- Box-box face contact uses the vertices inside the other box, not a clipped polygon. It is stable for resting
  stacks but gives a rougher patch than a full clipping manifold for strongly offset boxes.
- Tall stacks (more than about 6 boxes) need more solver iterations or will eventually lean.
- Only convex primitives. No capsules, compound shapes or triangle meshes yet.
- The physics world is separate from the `Scene`: bodies are not yet linked to scene entities.
- Single threaded. Performance has not been profiled on a device.

## Next steps
Link bodies to scene entities (a physics component plus transform sync), capsules, sleeping, joints, then 2D physics
on the same solver design.
