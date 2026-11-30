# Android application shell

This is the first Android host for the portable C++ engine. Kotlin owns the Activity and
OpenGL ES surface lifecycle; JNI forwards lifecycle and camera operations; the C++ engine owns
the scene, geometry, camera math, and render packets. The GLES 3 renderer is an Android-only
backend. The host CMake build remains independent of Android and can run its unit tests without
an SDK or GPU.

The current shell starts in landscape and renders a rotating procedural cube. One-finger drag
orbits the camera; two-finger drag pans and pinching zooms. This validates the Android -> JNI ->
C++ engine -> GLES renderer path. It is not yet the full modeling UI or a production renderer.

Build with Android Gradle Plugin 9.5.3, Gradle 9.6.0, Android SDK Platform 36,
NDK 28.2.13676358, and CMake 3.31.0. The root CMake project is linked from the app module.
