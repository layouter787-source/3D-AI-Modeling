package com.layouter.aimodeling

internal enum class EditorTool { SELECT, MOVE, ROTATE, SCALE }

/**
 * UI-side editor state. It only tracks what the interface needs to draw itself.
 * The native engine does not consume the active tool or the history flags yet.
 */
internal class EditorState {
    var activeTool: EditorTool = EditorTool.SELECT
        private set
    var canUndo: Boolean = false
        private set
    var canRedo: Boolean = false
        private set

    private val listeners = mutableListOf<() -> Unit>()

    fun addListener(listener: () -> Unit) {
        listeners.add(listener)
    }

    fun selectTool(tool: EditorTool) {
        if (tool == activeTool) return
        activeTool = tool
        notifyChanged()
    }

    fun setHistory(canUndo: Boolean, canRedo: Boolean) {
        if (canUndo == this.canUndo && canRedo == this.canRedo) return
        this.canUndo = canUndo
        this.canRedo = canRedo
        notifyChanged()
    }

    private fun notifyChanged() {
        for (listener in listeners) listener()
    }
}
