package ai.amatch.threed;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class EditorView extends View {
    public interface Host { void openAi(); void exportScene(); }
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint stroke = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final ArrayList<SceneObject> objects = new ArrayList<>();
    private final ArrayList<ArrayList<SceneObject>> history = new ArrayList<>();
    private final Host host;
    private int selectedId = -1, nextId = 1;
    private float yaw = -.35f, pitch = .35f, zoom = 1f, downX, downY;
    private long downAt;
    private String mode = "MOVE";

    public EditorView(Context context, Host host) {
        super(context); this.host = host; setBackgroundColor(Color.rgb(16, 19, 24));
        stroke.setStyle(Paint.Style.STROKE); stroke.setStrokeWidth(1f);
        add(SceneObject.Kind.CUBE, "Cubo principal", -1.1f, .25f, 0f, SceneObject.palette(0));
        add(SceneObject.Kind.SPHERE, "Esfera suave", .95f, 1.0f, .15f, SceneObject.palette(1));
        add(SceneObject.Kind.CYLINDER, "Cilindro base", .15f, -.9f, -.35f, SceneObject.palette(2));
    }

    public List<SceneObject> snapshot() { return Collections.unmodifiableList(objects); }
    public int selectedId() { return selectedId; }
    public void addPrimitive(SceneObject.Kind kind) { pushHistory(); add(kind, kind.name().toLowerCase() + " novo", 0f, .45f, 0f, SceneObject.palette(objects.size())); invalidate(); }
    private void add(SceneObject.Kind kind, String name, float x, float y, float z, int color) { SceneObject object = new SceneObject(nextId++, kind, name, x, y, z, color); objects.add(object); selectedId = object.id; }
    public void duplicateSelected() { SceneObject object = find(selectedId); if (object == null) return; pushHistory(); SceneObject copy = object.copy(nextId++); objects.add(copy); selectedId = copy.id; invalidate(); }
    public void deleteSelected() { if (find(selectedId) == null) return; pushHistory(); objects.remove(find(selectedId)); selectedId = objects.isEmpty() ? -1 : objects.get(objects.size() - 1).id; invalidate(); }
    public void setMode(String value) { mode = value; invalidate(); }
    public void nudge(float dx, float dy, float dz) { SceneObject object = find(selectedId); if (object == null) return; pushHistory(); if (mode.equals("MOVE")) { object.x += dx; object.y += dy; object.z += dz; } else if (mode.equals("ROTATE")) object.ry += dx * 15f + dy * 15f; else { object.sx = clamp(object.sx + dx * .12f, .35f, 3f); object.sy = clamp(object.sy + dy * .12f, .35f, 3f); object.sz = clamp(object.sz + dz * .12f, .35f, 3f); } invalidate(); }
    public void setColor(int color) { SceneObject object = find(selectedId); if (object == null) return; pushHistory(); object.color = color; invalidate(); }
    public void undo() { if (history.isEmpty()) return; ArrayList<SceneObject> previous = history.remove(history.size() - 1); objects.clear(); for (SceneObject object : previous) objects.add(copyObject(object)); selectedId = objects.isEmpty() ? -1 : objects.get(objects.size() - 1).id; invalidate(); }
    private void pushHistory() { ArrayList<SceneObject> copy = new ArrayList<>(); for (SceneObject object : objects) copy.add(copyObject(object)); if (history.size() >= 30) history.remove(0); history.add(copy); }
    private SceneObject copyObject(SceneObject source) { SceneObject object = new SceneObject(source.id, source.kind, source.name, source.x, source.y, source.z, source.color); object.rx = source.rx; object.ry = source.ry; object.rz = source.rz; object.sx = source.sx; object.sy = source.sy; object.sz = source.sz; object.visible = source.visible; return object; }
    private SceneObject find(int id) { for (SceneObject object : objects) if (object.id == id) return object; return null; }
    private float clamp(float value, float min, float max) { return Math.max(min, Math.min(max, value)); }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas); float w = getWidth(), h = getHeight();
        paint.setStyle(Paint.Style.FILL); paint.setColor(Color.rgb(16, 19, 24)); canvas.drawRect(0, 0, w, h, paint);
        drawHeader(canvas, w); drawGrid(canvas, w, h); drawObjects(canvas, w, h); drawBottomBar(canvas, w, h);
    }
    private void drawHeader(Canvas canvas, float w) {
        paint.setColor(Color.rgb(23, 27, 34)); canvas.drawRect(0, 0, w, 76, paint);
        text(canvas, "AMATCH 3D AI", 22, 28, 22, Color.rgb(244, 241, 234), true); text(canvas, "STUDIO / CENA 01", 22, 51, 10, Color.rgb(142, 152, 165), true);
        button(canvas, w - 220, 18, 62, 38, "UNDO", history.isEmpty() ? Color.rgb(45, 51, 60) : Color.rgb(42, 49, 59));
        button(canvas, w - 148, 18, 62, 38, "EXPORT", Color.rgb(244, 162, 97));
        button(canvas, w - 76, 18, 58, 38, "AI", Color.rgb(113, 183, 255));
    }
    private void drawGrid(Canvas canvas, float w, float h) {
        float cx = w / 2f, cy = h / 2f - 5; stroke.setColor(Color.rgb(42, 49, 59)); stroke.setStrokeWidth(1f);
        for (int i = -10; i <= 10; i++) { float y = cy + i * 28; canvas.drawLine(0, y, w, y, stroke); float x = cx + i * 38; canvas.drawLine(x, 76, x + (cx - x) * .75f, h - 88, stroke); }
        stroke.setColor(Color.rgb(244, 162, 97)); stroke.setStrokeWidth(2f); canvas.drawLine(cx, 92, cx, h - 98, stroke); stroke.setColor(Color.rgb(113, 183, 255)); canvas.drawLine(cx - 150, cy, cx + 150, cy, stroke);
        text(canvas, "Y", cx + 8, 103, 10, Color.rgb(244, 162, 97), true); text(canvas, "X", cx + 155, cy - 5, 10, Color.rgb(113, 183, 255), true);
    }
    private void drawObjects(Canvas canvas, float w, float h) {
        float cx = w / 2f, cy = h / 2f - 5;
        for (SceneObject object : objects) { if (!object.visible) continue; float px = cx + (object.x * 62 + object.z * 25) * zoom; float py = cy - (object.y * 48 - object.z * 14) * zoom; float size = 52f * object.sx * zoom; drawShape(canvas, object, px, py, size); }
    }
    private void drawShape(Canvas canvas, SceneObject object, float x, float y, float size) {
        boolean selected = object.id == selectedId; int base = object.color; paint.setStyle(Paint.Style.FILL); paint.setColor(base); RectF body = new RectF(x - size / 2, y - size / 2, x + size / 2, y + size / 2);
        if (object.kind == SceneObject.Kind.SPHERE) canvas.drawOval(body, paint); else if (object.kind == SceneObject.Kind.CYLINDER) { canvas.drawRoundRect(new RectF(x - size / 2, y - size * .35f, x + size / 2, y + size * .42f), 8, 8, paint); paint.setColor(adjust(base, 1.2f)); canvas.drawOval(new RectF(x - size / 2, y - size * .48f, x + size / 2, y - size * .22f), paint); } else { canvas.drawRoundRect(body, 8, 8, paint); Path top = new Path(); top.moveTo(x - size / 2 + 6, y - size / 2); top.lineTo(x - size / 2 + 20, y - size / 2 - 13); top.lineTo(x + size / 2 + 7, y - size / 2 - 13); top.lineTo(x + size / 2, y - size / 2); top.close(); paint.setColor(adjust(base, 1.22f)); canvas.drawPath(top, paint); }
        if (selected) { stroke.setStyle(Paint.Style.STROKE); stroke.setStrokeWidth(3f); stroke.setColor(Color.rgb(244, 162, 97)); canvas.drawRect(body.left - 8, body.top - 8, body.right + 8, body.bottom + 8, stroke); text(canvas, object.name, x - size / 2, y + size / 2 + 24, 11, Color.rgb(244, 241, 234), true); }
    }
    private int adjust(int color, float factor) { return Color.rgb(Math.min(255, (int)(Color.red(color) * factor)), Math.min(255, (int)(Color.green(color) * factor)), Math.min(255, (int)(Color.blue(color) * factor))); }
    private void drawBottomBar(Canvas canvas, float w, float h) {
        paint.setColor(Color.rgb(23, 27, 34)); canvas.drawRect(0, h - 84, w, h, paint); text(canvas, "ADICIONAR FORMA", 18, h - 62, 10, Color.rgb(142, 152, 165), true);
        button(canvas, 18, h - 50, 92, 34, "+ CUBO", Color.rgb(244, 162, 97)); button(canvas, 116, h - 50, 104, 34, "+ ESFERA", Color.rgb(113, 183, 255)); button(canvas, 226, h - 50, 116, 34, "+ CILINDRO", Color.rgb(182, 232, 120));
        button(canvas, w - 286, h - 50, 82, 34, "MOVER", mode.equals("MOVE") ? Color.rgb(244, 162, 97) : Color.rgb(42,49,59)); button(canvas, w - 196, h - 50, 82, 34, "RODAR", mode.equals("ROTATE") ? Color.rgb(244, 162, 97) : Color.rgb(42,49,59)); button(canvas, w - 106, h - 50, 88, 34, "ESCALA", mode.equals("SCALE") ? Color.rgb(244, 162, 97) : Color.rgb(42,49,59));
    }
    private void button(Canvas canvas, float x, float y, float width, float height, String label, int color) { paint.setColor(color); canvas.drawRoundRect(new RectF(x, y, x + width, y + height), 10, 10, paint); text(canvas, label, x + 10, y + 22, 10, color == Color.rgb(244,162,97) || color == Color.rgb(113,183,255) || color == Color.rgb(182,232,120) ? Color.rgb(16,19,24) : Color.rgb(244,241,234), true); }
    private void text(Canvas canvas, String value, float x, float y, float size, int color, boolean bold) { paint.setStyle(Paint.Style.FILL); paint.setColor(color); paint.setTextSize(size); paint.setTypeface(bold ? android.graphics.Typeface.DEFAULT_BOLD : android.graphics.Typeface.DEFAULT); canvas.drawText(value, x, y, paint); }

    @Override public boolean onTouchEvent(MotionEvent event) {
        float x = event.getX(), y = event.getY();
        if (event.getAction() == MotionEvent.ACTION_DOWN) { downX = x; downY = y; downAt = System.currentTimeMillis(); return true; }
        if (event.getAction() == MotionEvent.ACTION_MOVE) { yaw += (x - downX) * .003f; pitch = clamp(pitch + (y - downY) * .003f, -.8f, .8f); downX = x; downY = y; invalidate(); return true; }
        if (event.getAction() == MotionEvent.ACTION_UP) {
            if (System.currentTimeMillis() - downAt < 280 && Math.abs(x - downX) < 18 && Math.abs(y - downY) < 18) handleTap(x, y);
            return true;
        }
        return true;
    }
    private void handleTap(float x, float y) {
        float h = getHeight(), w = getWidth();
        if (y < 78) { if (x > w - 155 && x <= w - 76) host.exportScene(); else if (x > w - 76) host.openAi(); else if (x > w - 220) undo(); invalidate(); return; }
        if (y > h - 86) { if (x < 112) addPrimitive(SceneObject.Kind.CUBE); else if (x < 224) addPrimitive(SceneObject.Kind.SPHERE); else if (x < 350) addPrimitive(SceneObject.Kind.CYLINDER); else if (x > w - 300 && x < w - 205) setMode("MOVE"); else if (x < w - 110) setMode("ROTATE"); else setMode("SCALE"); return; }
        float cx = w / 2f, cy = h / 2f - 5; float best = 55f, bestDistance = Float.MAX_VALUE;
        for (SceneObject object : objects) { float px = cx + (object.x * 62 + object.z * 25) * zoom, py = cy - (object.y * 48 - object.z * 14) * zoom; float distance = (float)Math.hypot(x - px, y - py); if (distance < best && distance < bestDistance) { selectedId = object.id; bestDistance = distance; } }
        invalidate();
    }
}
