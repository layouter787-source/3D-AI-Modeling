package com.layouter.aimodeling

import android.app.Activity
import android.graphics.Color
import android.os.Bundle
import android.view.Gravity
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.TextView

class MainActivity : Activity() {
    private lateinit var viewport: EngineSurfaceView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        val root = FrameLayout(this).apply {
            setBackgroundColor(Color.rgb(20, 23, 27))
        }

        viewport = EngineSurfaceView(this)
        root.addView(
            viewport,
            FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
            )
        )

        val title = TextView(this).apply {
            text = "AI MODELING 3D   •   ENGINE CORE"
            textSize = 12f
            setTextColor(Color.rgb(225, 230, 236))
            setPadding(18, 10, 18, 10)
            setBackgroundColor(0xCC20262D.toInt())
        }
        val titleParams = FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT,
            ViewGroup.LayoutParams.WRAP_CONTENT,
            Gravity.TOP or Gravity.CENTER_HORIZONTAL
        ).apply {
            topMargin = 14
        }
        root.addView(title, titleParams)
        setContentView(root)
    }

    override fun onResume() {
        super.onResume()
        if (::viewport.isInitialized) viewport.onResume()
    }

    override fun onPause() {
        if (::viewport.isInitialized) viewport.onPause()
        super.onPause()
    }
}
