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
All of these go through `EditorSession` (portable C++, tested on desktop); the JNI layer only forwards calls.
- Orbit, pan and zoom: one finger orbits, two fingers pan and zoom, plus zoom buttons.
- Tap an object to select it (oriented bounding box picking); tap empty space to clear. The selected object is drawn in the accent color.
- Add cube: creates a cube as one undoable action and selects it.
- Delete: removes the selected object and its children as one undoable action. Disabled with no selection.
- Undo and Redo: buttons enable and disable from the native history state. Selection returns with a restored object.
- Move tool: with an object selected, a gizmo with three colored axes appears on it at a constant size on screen.
  Drag an axis with one finger to move the object along that world axis; the grabbed axis turns yellow.
  A whole drag is ONE undo step. A second finger turns the gesture into camera navigation and ends the drag.
  An axis that points almost along the view direction cannot be grabbed.

## What is UI only, not yet connected
- Rotate and Scale: the buttons select the tool and show its name, but there is no gizmo for them yet.
- The gizmo is drawn with stretched cubes and is depth-tested, so the object can hide part of an axis.
- Only the cube mesh exists as a drawable asset, so Add creates cubes only.

## Verification status
- Editing logic (`EditorSession`) is covered by `tests/editor_session_tests.cpp` and `tests/gizmo_tests.cpp`, and runs under ASan and UBSan.
- `jni_bridge.cpp` was syntax and type checked on desktop with the OpenJDK `jni.h` and a stub `android/log.h`
  (no warnings with `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`). It has not been built with the NDK or run.
- Kotlin compiles against the Android 34 API with warnings as errors. A script confirmed that every `external`
  function has a matching JNI symbol with the same argument and return types.
- Resource linking (aapt), the APK build and the on-device look and touch feel have not been verified in this
  environment; check them on the CI build and a device.
