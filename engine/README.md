# Engine module

The public C++ API lives under include/a3d; implementation lives under src.
The core is portable and has no Android or graphics API dependencies.

Implemented core modules: result/error handling, generation-safe entity and resource handles,
scene hierarchy, 3D math, indexed triangle meshes, procedural primitives, command history,
backend-neutral render-device contract, project metadata/archive, bounded typed input queue,
orbit viewport camera, and bounded engine lifecycle scheduling.

The Android-only C++ adapter lives in android/app/src/main/cpp. It provides the JNI entry
points and the first OpenGL ES 3 renderer implementation. It must remain a platform layer;
the portable engine cannot include GLES or Android headers.
