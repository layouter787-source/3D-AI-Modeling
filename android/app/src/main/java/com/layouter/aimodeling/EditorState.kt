package com.layouter.aimodeling

internal enum class EditorTool { SELECT, MOVE, ROTATE, SCALE }

/**
 * UI-side editor state. The history and selection flags mirror the native editor session and are
 * refreshed from it after every action. The active tool is mirrored to the native session by the UI;
 * only Move has an effect in the engine so far.
 */
internal class EditorState {
    var activeTool: EditorTool = EditorTool.SELECT
        private set
    var canUndo: Boolean = false
        private set
    var canRedo: Boolean = false
        private set
    var hasSelection: Boolean = false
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

    /** Applies the bit flags returned by [NativeBridge.nativeEditorStatus]. */
    fun applyNativeStatus(status: Int) {
        val undo = (status and NativeBridge.STATUS_CAN_UNDO) != 0
        val redo = (status and NativeBridge.STATUS_CAN_REDO) != 0
        val selection = (status and NativeBridge.STATUS_HAS_SELECTION) != 0
        if (undo == canUndo && redo == canRedo && selection == hasSelection) return
        canUndo = undo
        canRedo = redo
        hasSelection = selection
        notifyChanged()
    }

    private fun notifyChanged() {
        for (listener in listeners) listener()
    }
}
