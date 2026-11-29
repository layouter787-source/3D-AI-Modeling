package ai.amatch.threed;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.graphics.Color;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;
import org.json.JSONArray;
import org.json.JSONObject;

public final class MainActivity extends Activity implements EditorView.Host {
    private EditorView editor;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state); getWindow().setStatusBarColor(Color.rgb(16, 19, 24)); getWindow().setNavigationBarColor(Color.rgb(16, 19, 24));
        editor = new EditorView(this, this); setContentView(editor);
    }

    @Override public void openAi() {
        LinearLayout layout = new LinearLayout(this); layout.setOrientation(LinearLayout.VERTICAL); layout.setPadding(28, 8, 28, 0);
        TextView hint = new TextView(this); hint.setText("Exemplos: adiciona uma esfera azul · duplica · remove · aumenta · muda para verde"); hint.setTextColor(Color.DKGRAY); layout.addView(hint);
        EditText input = new EditText(this); input.setSingleLine(true); input.setHint("O que queres construir?"); layout.addView(input);
        new AlertDialog.Builder(this).setTitle("Forma AI").setMessage("Assistente local para o MVP. A futura IA por API key será opcional e configurável.").setView(layout).setNegativeButton("Cancelar", null).setPositiveButton("Executar", (dialog, which) -> executeCommand(input.getText().toString())).show();
    }

    private void executeCommand(String raw) {
        String command = raw.toLowerCase().trim();
        if (command.contains("esfera")) editor.addPrimitive(SceneObject.Kind.SPHERE);
        else if (command.contains("cilindro")) editor.addPrimitive(SceneObject.Kind.CYLINDER);
        else if (command.contains("cone")) editor.addPrimitive(SceneObject.Kind.CONE);
        else if (command.contains("cubo") || command.contains("cria") || command.contains("adiciona")) editor.addPrimitive(SceneObject.Kind.CUBE);
        else if (command.contains("duplica") || command.contains("copia")) editor.duplicateSelected();
        else if (command.contains("remove") || command.contains("apaga")) editor.deleteSelected();
        else if (command.contains("maior") || command.contains("aumenta")) editor.nudge(.8f, .8f, .8f);
        else { Toast.makeText(this, "Tenta: adiciona uma esfera, duplica ou remove", Toast.LENGTH_LONG).show(); return; }
        Toast.makeText(this, "Comando aplicado à cena", Toast.LENGTH_SHORT).show();
    }

    @Override public void exportScene() {
        try {
            JSONObject root = new JSONObject(); JSONArray array = new JSONArray();
            for (SceneObject object : editor.snapshot()) { JSONObject value = new JSONObject(); value.put("id", object.id).put("name", object.name).put("type", object.kind.name().toLowerCase()).put("position", new JSONArray().put(object.x).put(object.y).put(object.z)).put("rotation", new JSONArray().put(object.rx).put(object.ry).put(object.rz)).put("scale", new JSONArray().put(object.sx).put(object.sy).put(object.sz)).put("color", object.color); array.put(value); }
            root.put("app", "AMATCH 3D AI").put("version", 1).put("objects", array);
            Intent send = new Intent(Intent.ACTION_SEND); send.setType("application/json"); send.putExtra(Intent.EXTRA_TEXT, root.toString(2)); startActivity(Intent.createChooser(send, "Partilhar cena AMATCH"));
        } catch (Exception error) { Toast.makeText(this, "Não foi possível exportar", Toast.LENGTH_SHORT).show(); }
    }
}
