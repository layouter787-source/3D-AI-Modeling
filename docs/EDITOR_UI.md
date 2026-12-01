# Editor UI (Android)

Floating, rounded panels over a full-screen viewport, in immersive mode. Built from plain framework
views (`EditorUi.kt`), so the Android module needs no extra dependencies. English strings are the
default; Portuguese lives in `values-pt`.

## Design tokens
- Colors (`values/colors.xml`): `surface_panel` 90% opaque dark, `accent` soft blue, `on_surface` and `on_surface_dim` text.
- Shapes: panels 22dp radius, buttons 16dp radius with ripple, chips 18dp radius, 1dp translucent stroke.
- Icons: 24dp stroke vectors (2dp, round caps), tinted by state: default, activated (accent), disabled (dimmed).
- Touch targets: 48dp. Every icon button has a content description and a tooltip.

## What is wired to the engine
- One finger orbits, two fingers pan and zoom (existing JNI calls).
- Zoom in and zoom out buttons call `nativeZoom` on the GL thread.

## What is UI only, not yet connected
- Select, Move, Rotate and Scale: the active tool is tracked in `EditorState` and highlighted, but the
  viewport does not act on it yet (needs picking and gizmos in the engine, then JNI).
- Undo and Redo: shown disabled. The C++ `CommandHistory` and scene commands exist, but are not exposed through JNI.

## Verification status
Kotlin compiles against the Android 34 API with warnings as errors. Resource linking (aapt), the APK build
and the on-device look have not been verified in this environment; check them on the CI build and a device.
