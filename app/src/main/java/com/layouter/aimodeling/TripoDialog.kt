package com.layouter.aimodeling

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import com.layouter.aimodeling.ai.SecretStore
import com.layouter.aimodeling.ai.TripoApi
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

@Composable
fun TripoDialog(onClose: () -> Unit, onImported: () -> Unit) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val secrets = remember { SecretStore(context) }
    var key by remember { mutableStateOf(secrets.get(KEY_NAME).orEmpty()) }
    var prompt by remember { mutableStateOf("") }
    var status by remember { mutableStateOf("API Tripo · Texto para modelo 3D") }
    var error by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }
    var modelFile by remember { mutableStateOf<File?>(null) }
    var imported by remember { mutableStateOf(false) }

    val saveLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.CreateDocument("model/gltf-binary")
    ) { uri ->
        val source = modelFile
        if (uri != null && source?.isFile == true) {
            scope.launch {
                val result = withContext(Dispatchers.IO) {
                    runCatching {
                        context.contentResolver.openOutputStream(uri)?.use { output ->
                            source.inputStream().buffered().use { it.copyTo(output, 64 * 1024) }
                        } ?: error("Não foi possível abrir o destino.")
                    }
                }
                status = if (result.isSuccess) "GLB exportado para o local escolhido."
                else "Falha ao guardar: ${result.exceptionOrNull()?.message}"
            }
        }
    }

    AlertDialog(
        onDismissRequest = { if (!busy) onClose() },
        title = { Text("Tripo AI · Gerar 3D") },
        text = {
            Column(
                modifier = Modifier.fillMaxWidth(),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Text("Gera um modelo 3D a partir de texto. Quando terminar, o app importa-o automaticamente para a cena. Também podes guardar o GLB.")
                OutlinedTextField(
                    value = key,
                    onValueChange = { key = it; error = null },
                    modifier = Modifier.fillMaxWidth(),
                    label = { Text("API key Tripo (tsk_…)") },
                    singleLine = true,
                    enabled = !busy,
                    visualTransformation = PasswordVisualTransformation(),
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Password)
                )
                OutlinedTextField(
                    value = prompt,
                    onValueChange = { prompt = it; error = null },
                    modifier = Modifier.fillMaxWidth(),
                    label = { Text("Descrição do modelo") },
                    minLines = 3,
                    maxLines = 6,
                    enabled = !busy
                )
                Text(status)
                error?.let {
                    Text(it, color = androidx.compose.material3.MaterialTheme.colorScheme.error)
                }
                Text(
                    "A importação cria uma malha editável na viewport e adiciona a operação ao histórico Undo/Redo. Texturas externas e animações do GLB ainda não são importadas.",
                    style = androidx.compose.material3.MaterialTheme.typography.bodySmall
                )
            }
        },
        confirmButton = {
            Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Button(
                    onClick = {
                        if (key.isBlank()) {
                            error = "Insere a chave de API do Tripo."
                            return@Button
                        }
                        secrets.put(KEY_NAME, key.trim())
                        busy = true
                        error = null
                        modelFile = null
                        imported = false
                        scope.launch {
                            try {
                                val generated = TripoApi.generate(context, key.trim(), prompt) { status = it }
                                modelFile = generated
                                status = "Modelo gerado. A importar automaticamente para a viewport…"
                                val result = withContext(Dispatchers.Default) {
                                    NativeBridge.importGlb(generated.absolutePath)
                                }
                                if (result.startsWith("OK:")) {
                                    imported = true
                                    status = "Modelo gerado e importado na cena. Já está selecionado."
                                    onImported()
                                } else {
                                    status = "GLB gerado, mas a importação automática falhou."
                                    error = result.removePrefix("ERR:").ifBlank {
                                        "Não foi possível importar o modelo para a viewport."
                                    }
                                }
                            } catch (e: CancellationException) {
                                throw e
                            } catch (e: Exception) {
                                error = e.message ?: "Erro ao gerar ou importar o modelo Tripo."
                            } finally {
                                busy = false
                            }
                        }
                    },
                    enabled = !busy && prompt.trim().length >= 3
                ) { Text(if (busy) "A gerar…" else "Gerar modelo") }

                if (modelFile?.isFile == true && !busy) {
                    if (!imported) Button(
                        onClick = {
                            val source = modelFile
                            if (source?.isFile != true) {
                                error = "O ficheiro GLB temporário já não está disponível. Gera novamente o modelo."
                                return@Button
                            }
                            busy = true
                            error = null
                            scope.launch {
                                var importedSuccessfully = false
                                try {
                                    status = "A importar a malha para a viewport…"
                                    val result = withContext(Dispatchers.Default) {
                                        NativeBridge.importGlb(source.absolutePath)
                                    }
                                    if (result.startsWith("OK:")) {
                                        status = "Modelo importado na cena com sucesso."
                                        imported = true
                                        onImported()
                                        importedSuccessfully = true
                                    } else {
                                        error = result.removePrefix("ERR:").ifBlank {
                                            "O importador nativo não conseguiu carregar o modelo."
                                        }
                                    }
                                } catch (e: CancellationException) {
                                    throw e
                                } catch (e: Exception) {
                                    error = e.message ?: "Falha ao importar o modelo para a cena."
                                } finally {
                                    busy = false
                                }
                                if (importedSuccessfully) status = "Modelo importado com sucesso."
                            }
                        }
                    ) { Text("Importar para a cena") }

                    Button(onClick = { saveLauncher.launch("tripo-model.glb") }) {
                        Text("Guardar GLB")
                    }
                }
            }
        },
        dismissButton = {
            TextButton(onClick = onClose, enabled = !busy) { Text("Fechar") }
        }
    )
}

private const val KEY_NAME = "tripo_api_key"
