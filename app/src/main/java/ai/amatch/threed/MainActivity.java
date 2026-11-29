package ai.amatch.threed;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.ArrayAdapter;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.BufferedReader;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

public final class MainActivity extends Activity implements EditorView.Host {
    private static final String PREFS = "amatch_ai_settings";
    private static final String KEY_API = "api_key";
    private static final String KEY_MODEL = "model";
    private static final String API_URL = "https://api.openai.com/v1/chat/completions";
    private EditorView editor;
    private SharedPreferences settings;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state); getWindow().setStatusBarColor(Color.rgb(16, 19, 24)); getWindow().setNavigationBarColor(Color.rgb(16, 19, 24));
        settings = getSharedPreferences(PREFS, MODE_PRIVATE);
        editor = new EditorView(this, this); setContentView(editor);
    }

    @Override public void openAi() {
        LinearLayout layout = new LinearLayout(this); layout.setOrientation(LinearLayout.VERTICAL); layout.setPadding(28, 8, 28, 0);
        TextView info = new TextView(this); info.setText("A tua chave é usada apenas no dispositivo e enviada diretamente para a API. Não é incluída nas exportações."); info.setTextColor(Color.DKGRAY); layout.addView(info);
        EditText key = new EditText(this); key.setSingleLine(true); key.setInputType(0x00000081); key.setHint("API key (sk-…)"); key.setText(settings.getString(KEY_API, "")); layout.addView(key);
        Spinner models = new Spinner(this); String[] modelNames = {"gpt-4o-mini", "gpt-4.1-mini", "gpt-4.1", "o4-mini"}; ArrayAdapter<String> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_dropdown_item, modelNames); models.setAdapter(adapter); String saved = settings.getString(KEY_MODEL, modelNames[0]); for (int i = 0; i < modelNames.length; i++) if (modelNames[i].equals(saved)) models.setSelection(i); layout.addView(models);
        EditText input = new EditText(this); input.setSingleLine(true); input.setHint("Descreve o que queres construir"); layout.addView(input);
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle("AMATCH AI — API").setMessage("Configura a API key e escolhe o modelo para gerar comandos de modelação.").setView(layout).setNegativeButton("Cancelar", null).setPositiveButton("Guardar e executar", null).create();
        dialog.setOnShowListener(ignored -> dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> { settings.edit().putString(KEY_API, key.getText().toString().trim()).putString(KEY_MODEL, models.getSelectedItem().toString()).apply(); String prompt = input.getText().toString().trim(); dialog.dismiss(); if (prompt.isEmpty()) Toast.makeText(this, "Configuração guardada", Toast.LENGTH_SHORT).show(); else if (key.getText().toString().trim().isEmpty()) executeCommand(prompt); else sendToApi(prompt, key.getText().toString().trim(), models.getSelectedItem().toString()); }));
        dialog.show();
    }

    private void sendToApi(String prompt, String apiKey, String model) {
        Toast.makeText(this, "AMATCH AI está a processar…", Toast.LENGTH_SHORT).show();
        new Thread(() -> {
            HttpURLConnection connection = null;
            try {
                connection = (HttpURLConnection) new URL(API_URL).openConnection(); connection.setRequestMethod("POST"); connection.setConnectTimeout(15000); connection.setReadTimeout(30000); connection.setDoOutput(true); connection.setRequestProperty("Authorization", "Bearer " + apiKey); connection.setRequestProperty("Content-Type", "application/json");
                JSONObject body = new JSONObject(); body.put("model", model); body.put("temperature", .2); JSONArray messages = new JSONArray(); messages.put(new JSONObject().put("role", "system").put("content", "És o AMATCH AI, assistente de modelação 3D. Responde com uma instrução curta em português para a aplicação. Usa apenas: adiciona cubo, adiciona esfera, adiciona cilindro, adiciona cone, duplica, remove, aumenta.")); messages.put(new JSONObject().put("role", "user").put("content", prompt)); body.put("messages", messages);
                byte[] payload = body.toString().getBytes(StandardCharsets.UTF_8); try (OutputStream out = connection.getOutputStream()) { out.write(payload); }
                int code = connection.getResponseCode(); InputStream stream = code >= 200 && code < 300 ? connection.getInputStream() : connection.getErrorStream(); String response = readAll(stream); if (code < 200 || code >= 300) throw new IllegalStateException("API HTTP " + code);
                String command = new JSONObject(response).getJSONArray("choices").getJSONObject(0).getJSONObject("message").getString("content"); runOnUiThread(() -> { executeCommand(command); Toast.makeText(this, "Comando gerado pelo modelo " + model, Toast.LENGTH_SHORT).show(); });
            } catch (Exception error) { runOnUiThread(() -> Toast.makeText(this, "Falha na API: " + error.getMessage(), Toast.LENGTH_LONG).show()); } finally { if (connection != null) connection.disconnect(); }
        }).start();
    }
    private String readAll(InputStream stream) throws Exception { if (stream == null) return ""; StringBuilder result = new StringBuilder(); try (BufferedReader reader = new BufferedReader(new InputStreamReader(stream, StandardCharsets.UTF_8))) { String line; while ((line = reader.readLine()) != null) result.append(line); } return result.toString(); }

    private void executeCommand(String raw) {
        String command = raw.toLowerCase().trim();
        if (command.contains("esfera")) editor.addPrimitive(SceneObject.Kind.SPHERE); else if (command.contains("cilindro")) editor.addPrimitive(SceneObject.Kind.CYLINDER); else if (command.contains("cone")) editor.addPrimitive(SceneObject.Kind.CONE); else if (command.contains("cubo") || command.contains("cria") || command.contains("adiciona")) editor.addPrimitive(SceneObject.Kind.CUBE); else if (command.contains("duplica") || command.contains("copia")) editor.duplicateSelected(); else if (command.contains("remove") || command.contains("apaga")) editor.deleteSelected(); else if (command.contains("maior") || command.contains("aumenta")) editor.nudge(.8f, .8f, .8f); else { Toast.makeText(this, "O modelo não devolveu um comando compatível", Toast.LENGTH_LONG).show(); return; }
        Toast.makeText(this, "Comando aplicado à cena", Toast.LENGTH_SHORT).show();
    }

    @Override public void exportScene() {
        try { JSONObject root = new JSONObject(); JSONArray array = new JSONArray(); for (SceneObject object : editor.snapshot()) { JSONObject value = new JSONObject(); value.put("id", object.id).put("name", object.name).put("type", object.kind.name().toLowerCase()).put("position", new JSONArray().put(object.x).put(object.y).put(object.z)).put("rotation", new JSONArray().put(object.rx).put(object.ry).put(object.rz)).put("scale", new JSONArray().put(object.sx).put(object.sy).put(object.sz)).put("color", object.color).put("subdivisions", object.subdivisions).put("triangulated", object.triangulated).put("smooth", object.smooth).put("bevel", object.bevel).put("extrusion", object.extrusion); array.put(value); } root.put("app", "AMATCH 3D AI").put("version", 2).put("objects", array); Intent send = new Intent(Intent.ACTION_SEND); send.setType("application/json"); send.putExtra(Intent.EXTRA_TEXT, root.toString(2)); startActivity(Intent.createChooser(send, "Partilhar cena AMATCH")); } catch (Exception error) { Toast.makeText(this, "Não foi possível exportar", Toast.LENGTH_SHORT).show(); }
    }
}
