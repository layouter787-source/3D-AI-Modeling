# Engine module

The public C++ API lives under include/a3d; runtime implementation lives under src.
The portable core is independent of Android and graphics APIs and is tested on a desktop host.

Implemented modules: result/error handling, generational entity and resource handles, scene
hierarchy, 3D math, indexed triangle meshes, primitive generators, editor command history,
backend-neutral renderer contract, project metadata and versioned .a3d asset-catalog archive,
and bounded engine lifecycle scheduling.

The .a3d v1 archive currently stores only project metadata/settings and safe relative asset
references. Scene contents and asset bytes are scheduled for later format revisions.
