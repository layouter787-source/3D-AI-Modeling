package com.layouter.aimodeling

import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.systemBarsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import org.json.JSONArray
import org.json.JSONObject

private const val MOVE_STEP = 0.25f
private const val ROTATE_STEP = 15f

private val palette = listOf(
    Triple(0.35f, 0.60f, 0.95f),
    Triple(0.90f, 0.30f, 0.30f),
    Triple(0.30f, 0.80f, 0.40f),
    Triple(0.95f, 0.80f, 0.25f),
    Triple(0.85f, 0.85f, 0.85f),
)

@Composable
fun EditorScreen() {
    val context = LocalContext.current
    val revision = remember { mutableIntStateOf(0) }
    val rev = revision.intValue
    val refresh: () -> Unit = { revision.intValue = revision.intValue + 1 }
    var showAi by remember { mutableStateOf(false) }
    var showExport by remember { mutableStateOf(false) }
    var exportedJson by remember { mutableStateOf("") }
    var importMessage by remember { mutableStateOf<String?>(null) }
    val importLauncher = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
        if (uri == null) return@rememberLauncherForActivityResult
        importMessage = importScene(context, uri)
        refresh()
    }

    val selected = remember(rev) { NativeBridge.getSelected() }
    val canUndo = remember(rev) { NativeBridge.canUndo() }
    val canRedo = remember(rev) { NativeBridge.canRedo() }

    Box(Modifier.fillMaxSize()) {
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { context -> ModelingSurfaceView(context).apply { onSceneChanged = refresh } }
        )

        Row(
            modifier = Modifier
                .align(Alignment.TopCenter)
                .systemBarsPadding()
                .padding(8.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            FilledTonalButton(onClick = { NativeBridge.undo(); refresh() }, enabled = canUndo) { Text("Desfazer") }
            FilledTonalButton(onClick = { NativeBridge.redo(); refresh() }, enabled = canRedo) { Text("Refazer") }
            FilledTonalButton(onClick = {
                exportedJson = NativeBridge.describeScene()
                showExport = true
            }) { Text("Exportar") }
            FilledTonalButton(onClick = { importLauncher.launch(arrayOf("application/json", "text/plain")) }) { Text("Importar") }
            Button(onClick = { showAi = !showAi }) { Text("IA") }
        }

        if (showAi) {
            AiPanel(
                onClose = { showAi = false },
                onSceneChanged = refresh,
                modifier = Modifier.align(Alignment.BottomCenter)
            )
        } else {
            Column(
                modifier = Modifier
                    .align(Alignment.BottomCenter)
                    .fillMaxWidth()
                    .background(Color(0xDD17191F))
                    .systemBarsPadding()
                    .padding(8.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                if (selected >= 0) {
                    SelectionTools(selected, refresh)
                    MeshTools(selected, refresh)
                }
                ViewportTools(refresh)
                PrimitiveBar(refresh)
            }
        }

        importMessage?.let { message ->
            AlertDialog(
                onDismissRequest = { importMessage = null },
                title = { Text("Importação") },
                text = { Text(message) },
                confirmButton = { TextButton(onClick = { importMessage = null }) { Text("OK") } }
            )
        }
    }

    if (showExport) {
        AlertDialog(
            onDismissRequest = { showExport = false },
            title = { Text("Cena exportada") },
            text = { Text(exportedJson.take(6000)) },
            confirmButton = {
                TextButton(onClick = {
                    val send = Intent(Intent.ACTION_SEND).apply {
                        type = "application/json"
                        putExtra(Intent.EXTRA_TEXT, exportedJson)
                    }
                    context.startActivity(Intent.createChooser(send, "Partilhar cena"))
                    showExport = false
                }) { Text("Partilhar") }
            },
            dismissButton = { TextButton(onClick = { showExport = false }) { Text("Fechar") } }
        )
    }
}

@Composable
private fun ToolButton(label: String, onClick: () -> Unit) {
    FilledTonalButton(
        onClick = onClick,
        contentPadding = PaddingValues(horizontal = 12.dp, vertical = 6.dp)
    ) { Text(label) }
}

@Composable
private fun SelectionTools(id: Int, refresh: () -> Unit) {
    val scroll1 = rememberScrollState()
    val scroll2 = rememberScrollState()
    val scroll3 = rememberScrollState()

    Row(Modifier.horizontalScroll(scroll1), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        ToolButton("X-") { NativeBridge.moveBy(id, -MOVE_STEP, 0f, 0f); refresh() }
        ToolButton("X+") { NativeBridge.moveBy(id, MOVE_STEP, 0f, 0f); refresh() }
        ToolButton("Y-") { NativeBridge.moveBy(id, 0f, -MOVE_STEP, 0f); refresh() }
        ToolButton("Y+") { NativeBridge.moveBy(id, 0f, MOVE_STEP, 0f); refresh() }
        ToolButton("Z-") { NativeBridge.moveBy(id, 0f, 0f, -MOVE_STEP); refresh() }
        ToolButton("Z+") { NativeBridge.moveBy(id, 0f, 0f, MOVE_STEP); refresh() }
    }

    Row(Modifier.horizontalScroll(scroll2), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        ToolButton("Rodar X-") { NativeBridge.rotateBy(id, -ROTATE_STEP, 0f, 0f); refresh() }
        ToolButton("Rodar Y+") { NativeBridge.rotateBy(id, 0f, ROTATE_STEP, 0f); refresh() }
        ToolButton("Rodar Z+") { NativeBridge.rotateBy(id, 0f, 0f, ROTATE_STEP); refresh() }
        ToolButton("Maior") { NativeBridge.scaleBy(id, 1.1f, 1.1f, 1.1f); refresh() }
        ToolButton("Menor") { NativeBridge.scaleBy(id, 0.9f, 0.9f, 0.9f); refresh() }
        ToolButton("Duplicar") { NativeBridge.cloneObject(id); refresh() }
        ToolButton("Apagar") { NativeBridge.deleteObject(id); refresh() }
    }

    Row(Modifier.horizontalScroll(scroll3), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        palette.forEach { (r, g, b) ->
            Button(
                onClick = { NativeBridge.setColor(id, r, g, b); refresh() },
                colors = ButtonDefaults.buttonColors(containerColor = Color(r, g, b)),
                contentPadding = PaddingValues(horizontal = 18.dp, vertical = 6.dp)
            ) { Text(" ") }
        }
    }
}

@Composable
private fun MeshTools(id: Int, refresh: () -> Unit) {
    Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        ToolButton("Extrudir") { NativeBridge.meshOp(id, "extrude", 0.15f, 1, null); refresh() }
        ToolButton("Bevel") { NativeBridge.meshOp(id, "bevel", 0.06f, 2, null); refresh() }
        ToolButton("Subdividir") { NativeBridge.meshOp(id, "subdivide", 0f, 1, null); refresh() }
        ToolButton("Suavizar") { NativeBridge.meshOp(id, "smooth", 0.35f, 2, null); refresh() }
        ToolButton("Normais suaves") { NativeBridge.meshOp(id, "soft_normals", 0f, 1, null); refresh() }
        ToolButton("Espelhar X") { NativeBridge.meshOp(id, "mirror", 0f, 0, null); refresh() }
    }
}

@Composable
private fun ViewportTools(refresh: () -> Unit) {
    Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        ToolButton("Sombreado") { NativeBridge.setDisplayMode("shaded"); refresh() }
        ToolButton("Wireframe") { NativeBridge.setDisplayMode("wireframe"); refresh() }
        ToolButton("Wire + sólido") { NativeBridge.setDisplayMode("wireframe_on_shaded"); refresh() }
        ToolButton("Objeto") { NativeBridge.setSelectMode("object"); refresh() }
        ToolButton("Face") { NativeBridge.setSelectMode("face"); refresh() }
        ToolButton("Vértice") { NativeBridge.setSelectMode("vertex"); refresh() }
    }
}

@Composable
private fun PrimitiveBar(refresh: () -> Unit) {
    Row(
        Modifier.horizontalScroll(rememberScrollState()),
        horizontalArrangement = Arrangement.spacedBy(6.dp)
    ) {
        PrimitiveType.values().forEach { type ->
            ToolButton("+ ${type.label}") {
                val size = 1f
                val y = if (type == PrimitiveType.PLANE) 0f else size / 2f
                val id = NativeBridge.addPrimitive(type.id, size, 0f, y, 0f)
                if (id >= 0) NativeBridge.select(id)
                refresh()
            }
        }
    }
}

private fun importScene(context: Context, uri: Uri): String {
    return try {
        val text = context.contentResolver.openInputStream(uri)?.bufferedReader()?.use { it.readText() }
            ?: return "Não foi possível ler o ficheiro."
        val root = JSONObject(text)
        val objects = root.optJSONArray("objects") ?: return "O ficheiro não contém uma lista de objetos."
        NativeBridge.clearScene()
        var imported = 0
        for (index in 0 until objects.length()) {
            val object = objects.optJSONObject(index) ?: continue
            val type = PrimitiveType.fromApiName(object.optString("type")) ?: continue
            val size = object.optDouble("size", 1.0).toFloat().coerceIn(0.01f, 100f)
            val position = object.optJSONArray("position").toFloatArray(3)
            val id = NativeBridge.addPrimitive(type.id, size, position[0], position[1], position[2])
            if (id < 0) continue
            val rotation = object.optJSONArray("rotation").toFloatArray(3)
            val scale = object.optJSONArray("scale").toFloatArray(3, 1f)
            NativeBridge.setTransform(id, position[0], position[1], position[2], rotation[0], rotation[1], rotation[2], scale[0], scale[1], scale[2])
            val color = object.optJSONArray("color").toFloatArray(3, 0.7f)
            NativeBridge.setColor(id, color[0], color[1], color[2])
            imported++
        }
        "Importados $imported objetos."
    } catch (error: Exception) {
        "Importação falhou: ${error.message ?: "formato inválido"}"
    }
}

private fun JSONArray?.toFloatArray(size: Int, fallback: Float = 0f): FloatArray {
    if (this == null) return FloatArray(size) { fallback }
    return FloatArray(size) { index -> optDouble(index, fallback.toDouble()).toFloat() }
}
