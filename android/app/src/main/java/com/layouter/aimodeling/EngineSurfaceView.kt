package com.layouter.aimodeling

import android.content.Context
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import android.view.ViewConfiguration
import kotlin.math.hypot
import kotlin.math.ln

internal class EngineSurfaceView(context: Context) : GLSurfaceView(context), GLSurfaceView.Renderer {
    private var previousX = 0f
    private var previousY = 0f
    private var previousCenterX = 0f
    private var previousCenterY = 0f
    private var previousSpan = 0f
    private var previousFrameNanos = 0L

    // A tap is a short single-finger touch that never moves beyond the system touch slop.
    private val tapSlop = ViewConfiguration.get(context).scaledTouchSlop.toFloat()
    private var tapCandidate = false
    private var downX = 0f
    private var downY = 0f

    // True while a finger is dragging a gizmo axis; camera and tap handling stay out of the way.
    private var gizmoActive = false

    /** Called on the UI thread with the pixel position of a tap. */
    var onTap: ((Float, Float) -> Unit)? = null

    /** Called on the UI thread after a gizmo drag ends, so the UI can refresh the undo state. */
    var onGizmoReleased: (() -> Unit)? = null

    init {
        setEGLContextClientVersion(3)
        preserveEGLContextOnPause = false
        setRenderer(this)
        renderMode = RENDERMODE_CONTINUOUSLY
        isFocusable = true
        isFocusableInTouchMode = true
    }

    override fun onSurfaceCreated(
        gl: javax.microedition.khronos.opengles.GL10?,
        config: javax.microedition.khronos.egl.EGLConfig?
    ) {
        previousFrameNanos = 0L
        NativeBridge.nativeSurfaceCreated()
    }

    override fun onSurfaceChanged(
        gl: javax.microedition.khronos.opengles.GL10?,
        width: Int,
        height: Int
    ) {
        NativeBridge.nativeResize(width, height)
    }

    override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
        val now = System.nanoTime()
        val delta = if (previousFrameNanos == 0L) {
            1.0f / 60.0f
        } else {
            ((now - previousFrameNanos).coerceAtLeast(0L) / 1_000_000_000.0).toFloat()
        }
        previousFrameNanos = now
        NativeBridge.nativeFrame(delta)
    }

    /** Zooms the orbit camera by the same units a pinch gesture uses; positive zooms in. */
    fun zoomBy(steps: Float) {
        queueEvent { NativeBridge.nativeZoom(steps) }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                previousX = event.x
                previousY = event.y
                downX = event.x
                downY = event.y
                gizmoActive = NativeBridge.nativeGizmoBegin(event.x, event.y)
                tapCandidate = !gizmoActive
                return true
            }
            MotionEvent.ACTION_POINTER_DOWN -> {
                tapCandidate = false
                if (gizmoActive) finishGizmoDrag()  // A second finger turns the gesture into navigation.
                updateTwoFingerBaseline(event)
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                if (gizmoActive) {
                    NativeBridge.nativeGizmoDrag(event.x, event.y)
                    return true
                }
                if (event.pointerCount >= 2) {
                    val centerX = (event.getX(0) + event.getX(1)) * 0.5f
                    val centerY = (event.getY(0) + event.getY(1)) * 0.5f
                    val span = pointerSpan(event)
                    val dx = centerX - previousCenterX
                    val dy = centerY - previousCenterY
                    if (previousSpan > 1.0f && span > 1.0f) {
                        val zoom = ln((span / previousSpan).toDouble()).toFloat() * 6.0f
                        NativeBridge.nativeZoom(zoom)
                    }
                    NativeBridge.nativePan(dx, dy, height.toFloat().coerceAtLeast(1.0f))
                    previousCenterX = centerX
                    previousCenterY = centerY
                    previousSpan = span
                } else {
                    val x = event.x
                    val y = event.y
                    if (tapCandidate) {
                        // Hold the camera still until the finger clearly moves, so a tap does not orbit.
                        if (hypot((x - downX).toDouble(), (y - downY).toDouble()) > tapSlop) {
                            tapCandidate = false
                            previousX = x
                            previousY = y
                        }
                    } else {
                        NativeBridge.nativeOrbit(x - previousX, y - previousY)
                        previousX = x
                        previousY = y
                    }
                }
                return true
            }
            MotionEvent.ACTION_POINTER_UP -> {
                if (event.pointerCount > 1) {
                    val remainingIndex = if (event.actionIndex == 0) 1 else 0
                    previousX = event.getX(remainingIndex)
                    previousY = event.getY(remainingIndex)
                }
                return true
            }
            MotionEvent.ACTION_UP -> {
                if (gizmoActive) {
                    finishGizmoDrag()
                    return true
                }
                val isTap = tapCandidate &&
                    event.eventTime - event.downTime <= ViewConfiguration.getLongPressTimeout()
                tapCandidate = false
                if (isTap) onTap?.invoke(event.x, event.y)
                return true
            }
            MotionEvent.ACTION_CANCEL -> {
                tapCandidate = false
                if (gizmoActive) {
                    NativeBridge.nativeGizmoCancel()
                    gizmoActive = false
                    onGizmoReleased?.invoke()
                }
                return true
            }
        }
        return true
    }

    private fun finishGizmoDrag() {
        NativeBridge.nativeGizmoEnd()
        gizmoActive = false
        onGizmoReleased?.invoke()
    }

    private fun updateTwoFingerBaseline(event: MotionEvent) {
        previousCenterX = (event.getX(0) + event.getX(1)) * 0.5f
        previousCenterY = (event.getY(0) + event.getY(1)) * 0.5f
        previousSpan = pointerSpan(event)
    }

    private fun pointerSpan(event: MotionEvent): Float {
        if (event.pointerCount < 2) return 0f
        val dx = (event.getX(0) - event.getX(1)).toDouble()
        val dy = (event.getY(0) - event.getY(1)).toDouble()
        return hypot(dx, dy).toFloat()
    }
}
