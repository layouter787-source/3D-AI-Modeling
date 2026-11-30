package com.layouter.aimodeling

internal object NativeBridge {
    init {
        System.loadLibrary("a3d_android")
    }

    external fun nativeSurfaceCreated()
    external fun nativeResize(width: Int, height: Int)
    external fun nativeFrame(deltaSeconds: Float)
    external fun nativeOrbit(deltaX: Float, deltaY: Float)
    external fun nativePan(deltaX: Float, deltaY: Float, viewportHeight: Float)
    external fun nativeZoom(zoomSteps: Float)
}
