package com.layouter.aimodeling.ai

import android.content.Context
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.io.File
import java.net.HttpURLConnection
import java.net.URL

/** Cliente oficial Tripo OpenAPI: submit -> poll -> download GLB. */
object TripoApi {
    private const val ROOT = "https://api.tripo3d.ai/v2/openapi"

    suspend fun generate(context: Context, apiKey: String, prompt: String, onProgress: (String) -> Unit): File =
        withContext(Dispatchers.IO) {
            require(apiKey.isNotBlank()) { "Configura a chave de API do Tripo." }
            require(prompt.trim().length >= 3) { "Escreve uma descrição com pelo menos 3 caracteres." }

            val request = JSONObject()
                .put("type", "text_to_model")
                .put("prompt", prompt.trim())
            val created = jsonRequest("$ROOT/task", "POST", apiKey, request)
            val taskId = created.optJSONObject("data")?.optString("task_id").orEmpty()
            check(taskId.isNotBlank()) { "Tripo não devolveu task_id: ${created.toString().take(300)}" }
            onProgress("Tarefa criada: $taskId")

            var output: JSONObject? = null
            for (attempt in 0 until 150) {
                val response = jsonRequest("$ROOT/task/$taskId", "GET", apiKey)
                val data = response.optJSONObject("data") ?: JSONObject()
                val status = data.optString("status", "unknown")
                val progress = data.optInt("progress", -1)
                onProgress(if (progress in 0..100) "Tripo: $status · $progress%" else "Tripo: $status")
                when (status.lowercase()) {
                    "success" -> { output = data.optJSONObject("output"); break }
                    "failed", "cancelled", "canceled" -> error(
                        data.optString("message").ifBlank { data.optString("error").ifBlank { "A tarefa Tripo terminou com estado $status." } }
                    )
                }
                kotlinx.coroutines.delay(2_000)
            }
            val modelUrl = output?.optString("model_url").orEmpty()
                .ifBlank { output?.optString("pbr_model").orEmpty() }
                .ifBlank { output?.optString("model").orEmpty() }
                .ifBlank { output?.optString("glb").orEmpty() }
            check(modelUrl.startsWith("https://")) { "Tripo concluiu, mas não devolveu um URL GLB válido." }
            onProgress("A transferir modelo 3D…")
            val file = File(context.cacheDir, "tripo-${System.currentTimeMillis()}.glb")
            download(modelUrl, file)
            check(file.length() > 0) { "O ficheiro GLB descarregado está vazio." }
            onProgress("Modelo GLB pronto · ${file.length() / 1024} KB")
            file
        }

    private fun jsonRequest(url: String, method: String, key: String, body: JSONObject? = null): JSONObject {
        val connection = URL(url).openConnection() as HttpURLConnection
        try {
            connection.requestMethod = method
            connection.connectTimeout = 25_000
            connection.readTimeout = 60_000
            connection.setRequestProperty("Authorization", "Bearer $key")
            connection.setRequestProperty("Accept", "application/json")
            if (body != null) {
                connection.setRequestProperty("Content-Type", "application/json")
                connection.doOutput = true
                connection.outputStream.use { it.write(body.toString().toByteArray(Charsets.UTF_8)) }
            }
            val code = connection.responseCode
            val stream = if (code in 200..299) connection.inputStream else connection.errorStream
            val text = stream?.bufferedReader(Charsets.UTF_8)?.use { it.readText() }.orEmpty()
            if (code !in 200..299) {
                val message = runCatching { JSONObject(text).optString("message") }.getOrNull().orEmpty()
                throw IllegalStateException("Tripo HTTP $code: ${message.ifBlank { text.take(260) }}")
            }
            val result = JSONObject(text)
            val apiCode = result.optInt("code", 0)
            if (apiCode != 0) throw IllegalStateException("Tripo API $apiCode: ${result.optString("message", text.take(260))}")
            return result
        } finally { connection.disconnect() }
    }

    private fun download(url: String, target: File) {
        val connection = URL(url).openConnection() as HttpURLConnection
        try {
            connection.connectTimeout = 25_000
            connection.readTimeout = 120_000
            connection.inputStream.use { input ->
                target.outputStream().buffered().use { output -> input.copyTo(output, 64 * 1024) }
            }
        } finally { connection.disconnect() }
    }
}
