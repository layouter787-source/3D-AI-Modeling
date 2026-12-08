package com.layouter.aimodeling

internal object NativeBridge {
    // Bit flags returned by nativeEditorStatus. Keep in sync with jni_bridge.cpp.
    const val STATUS_CAN_UNDO = 1
    const val STATUS_CAN_REDO = 2
    const val STATUS_HAS_SELECTION = 4

    init {
        System.loadLibrary("a3d_android")
    }

    external fun nativeSurfaceCreated()
    external fun nativeResize(width: Int, height: Int)
    external fun nativeFrame(deltaSeconds: Float)
    external fun nativeOrbit(deltaX: Float, deltaY: Float)
    external fun nativePan(deltaX: Float, deltaY: Float, viewportHeight: Float)
    external fun nativeZoom(zoomSteps: Float)

    // Editing. Each call returns true when the engine accepted the action.
    external fun nativeAddCube(): Boolean
    external fun nativeDeleteSelected(): Boolean
    external fun nativeUndo(): Boolean
    external fun nativeRedo(): Boolean
    // Selects the object under a viewport pixel; a miss clears the selection. True when something was hit.
    external fun nativePick(xPixels: Float, yPixels: Float): Boolean
    external fun nativeEditorStatus(): Int

    // Tools and gizmo. Tool ids follow the EditorTool enum order: select, move, rotate, scale.
    external fun nativeSetTool(tool: Int): Boolean
    // Tries to grab a gizmo axis under the pixel; true when a drag started.
    external fun nativeGizmoBegin(xPixels: Float, yPixels: Float): Boolean
    external fun nativeGizmoDrag(xPixels: Float, yPixels: Float): Boolean
    // Commits the drag as one undoable move.
    external fun nativeGizmoEnd(): Boolean
    external fun nativeGizmoCancel()
}
