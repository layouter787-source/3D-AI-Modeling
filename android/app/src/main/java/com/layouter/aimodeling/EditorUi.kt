package com.layouter.aimodeling

import android.app.Activity
import android.content.res.ColorStateList
import android.graphics.Typeface
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.ImageButton
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.TextView

/**
 * Builds the floating editor interface on top of the viewport: header, tool rail, history
 * buttons, zoom buttons and transient hints. Built from plain framework views so the module has
 * no extra dependencies. Panels float over the viewport instead of reserving space around it.
 */
internal class EditorUi(
    private val activity: Activity,
    private val state: EditorState,
    private val viewport: EngineSurfaceView
) {
    private data class ToolSpec(val tool: EditorTool, val icon: Int, val label: Int)

    private val tools = listOf(
        ToolSpec(EditorTool.SELECT, R.drawable.ic_select, R.string.tool_select),
        ToolSpec(EditorTool.MOVE, R.drawable.ic_move, R.string.tool_move),
        ToolSpec(EditorTool.ROTATE, R.drawable.ic_rotate, R.string.tool_rotate),
        ToolSpec(EditorTool.SCALE, R.drawable.ic_scale, R.string.tool_scale)
    )

    private val iconTint = ColorStateList(
        arrayOf(
            intArrayOf(-android.R.attr.state_enabled),
            intArrayOf(android.R.attr.state_activated),
            intArrayOf()
        ),
        intArrayOf(
            activity.getColor(R.color.on_surface_disabled),
            activity.getColor(R.color.accent),
            activity.getColor(R.color.on_surface)
        )
    )

    private val toolButtons = LinkedHashMap<EditorTool, ImageButton>()
    private lateinit var undoButton: ImageButton
    private lateinit var redoButton: ImageButton
    private lateinit var deleteButton: ImageButton
    private lateinit var toolChip: TextView
    private lateinit var hintChip: TextView
    private var hintDismissed = false

    private val fadeToolChip = Runnable { toolChip.animate().alpha(0f).setDuration(200L).start() }
    private val fadeHint = Runnable { hintChip.animate().alpha(0f).setDuration(300L).start() }

    fun build(): View {
        val root = FrameLayout(activity)
        root.addView(
            viewport,
            FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)
        )

        val overlay = FrameLayout(activity)
        overlay.fitsSystemWindows = true
        overlay.clipChildren = false
        root.addView(
            overlay,
            FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)
        )

        overlay.addView(buildHeader(), cornerParams(Gravity.TOP or Gravity.START))
        overlay.addView(buildHistoryPanel(), cornerParams(Gravity.TOP or Gravity.END))
        overlay.addView(buildToolRail(), cornerParams(Gravity.START or Gravity.CENTER_VERTICAL))
        overlay.addView(buildZoomPanel(), cornerParams(Gravity.BOTTOM or Gravity.END))
        overlay.addView(buildActionsPanel(), cornerParams(Gravity.BOTTOM or Gravity.START))

        toolChip = chip()
        overlay.addView(toolChip, cornerParams(Gravity.TOP or Gravity.CENTER_HORIZONTAL))

        hintChip = chip()
        hintChip.text = activity.getString(R.string.hint_navigation)
        hintChip.alpha = 1f
        overlay.addView(hintChip, cornerParams(Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL))
        hintChip.postDelayed(fadeHint, HINT_VISIBLE_MILLIS)
        viewport.setOnTouchListener { _, event ->
            if (!hintDismissed && event.actionMasked == MotionEvent.ACTION_DOWN) dismissHint()
            false
        }

        viewport.onGizmoReleased = { syncFromNative() }
        viewport.onTap = { x, y ->
            NativeBridge.nativePick(x, y)
            syncFromNative()
        }

        state.addListener { refresh() }
        refresh()
        syncFromNative()
        return root
    }

    private fun buildHeader(): View {
        val logo = ImageView(activity).apply {
            setImageResource(R.drawable.ic_logo)
            imageTintList = ColorStateList.valueOf(activity.getColor(R.color.accent))
            layoutParams = LinearLayout.LayoutParams(dp(28), dp(28))
        }
        val title = TextView(activity).apply {
            text = activity.getString(R.string.header_title)
            textSize = 14f
            typeface = Typeface.DEFAULT_BOLD
            setTextColor(activity.getColor(R.color.on_surface))
        }
        val subtitle = TextView(activity).apply {
            text = activity.getString(R.string.header_subtitle)
            textSize = 11f
            setTextColor(activity.getColor(R.color.on_surface_dim))
        }
        val texts = LinearLayout(activity).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(10), 0, dp(6), 0)
            addView(title)
            addView(subtitle)
        }
        return panel(LinearLayout.HORIZONTAL).apply {
            gravity = Gravity.CENTER_VERTICAL
            setPadding(dp(14), dp(8), dp(12), dp(8))
            addView(logo)
            addView(texts)
        }
    }

    private fun buildHistoryPanel(): View {
        undoButton = iconButton(R.drawable.ic_undo, R.string.action_undo)
        redoButton = iconButton(R.drawable.ic_redo, R.string.action_redo)
        undoButton.setOnClickListener { runEdit { NativeBridge.nativeUndo() } }
        redoButton.setOnClickListener { runEdit { NativeBridge.nativeRedo() } }
        return panel(LinearLayout.HORIZONTAL).apply {
            addView(undoButton)
            addView(redoButton)
        }
    }

    private fun buildToolRail(): View {
        val rail = panel(LinearLayout.VERTICAL)
        for (spec in tools) {
            val button = iconButton(spec.icon, spec.label)
            button.setOnClickListener {
                state.selectTool(spec.tool)
                NativeBridge.nativeSetTool(spec.tool.ordinal)
                showToolChip(spec.label)
            }
            toolButtons[spec.tool] = button
            rail.addView(button)
        }
        return rail
    }

    private fun buildZoomPanel(): View {
        val zoomIn = iconButton(R.drawable.ic_zoom_in, R.string.action_zoom_in)
        val zoomOut = iconButton(R.drawable.ic_zoom_out, R.string.action_zoom_out)
        zoomIn.setOnClickListener { viewport.zoomBy(ZOOM_STEP) }
        zoomOut.setOnClickListener { viewport.zoomBy(-ZOOM_STEP) }
        return panel(LinearLayout.VERTICAL).apply {
            addView(zoomIn)
            addView(zoomOut)
        }
    }

    private fun buildActionsPanel(): View {
        val addButton = iconButton(R.drawable.ic_add, R.string.action_add_cube)
        deleteButton = iconButton(R.drawable.ic_delete, R.string.action_delete)
        addButton.setOnClickListener { runEdit { NativeBridge.nativeAddCube() } }
        deleteButton.setOnClickListener { runEdit { NativeBridge.nativeDeleteSelected() } }
        return panel(LinearLayout.HORIZONTAL).apply {
            addView(addButton)
            addView(deleteButton)
        }
    }

    private fun runEdit(action: () -> Boolean) {
        action()
        syncFromNative()
    }

    private fun syncFromNative() {
        state.applyNativeStatus(NativeBridge.nativeEditorStatus())
    }

    private fun refresh() {
        for ((tool, button) in toolButtons) button.isActivated = tool == state.activeTool
        undoButton.isEnabled = state.canUndo
        redoButton.isEnabled = state.canRedo
        deleteButton.isEnabled = state.hasSelection
    }

    private fun showToolChip(labelRes: Int) {
        toolChip.removeCallbacks(fadeToolChip)
        toolChip.text = activity.getString(labelRes)
        toolChip.animate().cancel()
        toolChip.animate().alpha(1f).setDuration(120L).start()
        toolChip.postDelayed(fadeToolChip, TOOL_CHIP_VISIBLE_MILLIS)
    }

    private fun dismissHint() {
        hintDismissed = true
        hintChip.removeCallbacks(fadeHint)
        fadeHint.run()
    }

    private fun panel(orientation: Int): LinearLayout = LinearLayout(activity).apply {
        this.orientation = orientation
        background = activity.getDrawable(R.drawable.bg_panel)
        setPadding(dp(6), dp(6), dp(6), dp(6))
        isClickable = true  // Keeps taps on a panel from reaching the viewport underneath.
    }

    private fun iconButton(iconRes: Int, labelRes: Int): ImageButton = ImageButton(activity).apply {
        setImageResource(iconRes)
        background = activity.getDrawable(R.drawable.bg_tool_button)
        imageTintList = iconTint
        scaleType = ImageView.ScaleType.CENTER
        val label = activity.getString(labelRes)
        contentDescription = label
        tooltipText = label
        layoutParams = LinearLayout.LayoutParams(dp(BUTTON_SIZE_DP), dp(BUTTON_SIZE_DP)).apply {
            setMargins(dp(2), dp(2), dp(2), dp(2))
        }
    }

    private fun chip(): TextView = TextView(activity).apply {
        background = activity.getDrawable(R.drawable.bg_chip)
        setTextColor(activity.getColor(R.color.on_surface))
        textSize = 12f
        setPadding(dp(14), dp(8), dp(14), dp(8))
        alpha = 0f
    }

    private fun cornerParams(gravity: Int): FrameLayout.LayoutParams =
        FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, gravity).apply {
            setMargins(dp(MARGIN_DP), dp(MARGIN_DP), dp(MARGIN_DP), dp(MARGIN_DP))
        }

    private fun dp(value: Int): Int = (value * activity.resources.displayMetrics.density + 0.5f).toInt()

    private companion object {
        const val BUTTON_SIZE_DP = 48  // Minimum recommended touch target.
        const val MARGIN_DP = 12
        const val ZOOM_STEP = 1.5f
        const val HINT_VISIBLE_MILLIS = 7000L
        const val TOOL_CHIP_VISIBLE_MILLIS = 1400L
    }
}
