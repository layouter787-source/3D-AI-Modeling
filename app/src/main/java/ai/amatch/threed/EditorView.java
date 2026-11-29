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

/** Viewport leve e independente: prepara o fluxo de edição para o renderer 3D nativo. */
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
    private String mode = "MOVE", displayMode = "SOLID_WIRE", selectionMode = "OBJECT";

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
    public void setDisplayMode(String value) { displayMode = value; invalidate(); }
    public void setSelectionMode(String value) { selectionMode = value; invalidate(); }
    public void meshOperation(String operation) {
        SceneObject object = find(selectedId); if (object == null) return; pushHistory();
        if (operation.equals("EXTRUDE")) object.extrusion = Math.min(2f, object.extrusion + .18f);
        else if (operation.equals("INSET")) { object.sx = clamp(object.sx - .06f, .35f, 3f); object.sy = clamp(object.sy - .06f, .35f, 3f); }
        else if (operation.equals("BEVEL")) object.bevel = Math.min(1f, object.bevel + .12f);
        else if (operation.equals("SUBDIVIDE")) object.subdivisions = Math.min(4, object.subdivisions + 1);
        else if (operation.equals("MIRROR")) object.sx = -object.sx;
        else if (operation.equals("TRIANGULATE")) object.triangulated = !object.triangulated;
        else if (operation.equals("SMOOTH")) object.smooth = !object.smooth;
        else if (operation.equals("DISSOLVE")) object.subdivisions = Math.max(0, object.subdivisions - 1);
        invalidate();
    }
    public void nudge(float dx, float dy, float dz) { SceneObject object = find(selectedId); if (object == null) return; pushHistory(); if (mode.equals("MOVE")) { object.x += dx; object.y += dy; object.z += dz; } else if (mode.equals("ROTATE")) object.ry += dx * 15f + dy * 15f; else { object.sx = clamp(object.sx + dx * .12f, .35f, 3f); object.sy = clamp(object.sy + dy * .12f, .35f, 3f); object.sz = clamp(object.sz + dz * .12f, .35f, 3f); } invalidate(); }
    public void setColor(int color) { SceneObject object = find(selectedId); if (object == null) return; pushHistory(); object.color = color; invalidate(); }
    public void undo() { if (history.isEmpty()) return; ArrayList<SceneObject> previous = history.remove(history.size() - 1); objects.clear(); for (SceneObject object : previous) objects.add(copyObject(object)); selectedId = objects.isEmpty() ? -1 : objects.get(objects.size() - 1).id; invalidate(); }
    private void pushHistory() { ArrayList<SceneObject> copy = new ArrayList<>(); for (SceneObject object : objects) copy.add(copyObject(object)); if (history.size() >= 30) history.remove(0); history.add(copy); }
    private SceneObject copyObject(SceneObject source) { SceneObject object = new SceneObject(source.id, source.kind, source.name, source.x, source.y, source.z, source.color); object.rx = source.rx; object.ry = source.ry; object.rz = source.rz; object.sx = source.sx; object.sy = source.sy; object.sz = source.sz; object.visible = source.visible; object.subdivisions = source.subdivisions; object.triangulated = source.triangulated; object.smooth = source.smooth; object.bevel = source.bevel; object.extrusion = source.extrusion; return object; }
    private SceneObject find(int id) { for (SceneObject object : objects) if (object.id == id) return object; return null; }
    private float clamp(float value, float min, float max) { return Math.max(min, Math.min(max, value)); }

    @Override protected void onDraw(Canvas canvas) { super.onDraw(canvas); float w = getWidth(), h = getHeight(); paint.setStyle(Paint.Style.FILL); paint.setColor(Color.rgb(16, 19, 24)); canvas.drawRect(0, 0, w, h, paint); drawHeader(canvas, w); drawGrid(canvas, w, h); drawObjects(canvas, w, h); drawBottomBar(canvas, w, h); }
    private void drawHeader(Canvas canvas, float w) { paint.setColor(Color.rgb(23, 27, 34)); canvas.drawRect(0, 0, w, 76, paint); text(canvas, "AMATCH 3D AI", 22, 28, 22, Color.rgb(244, 241, 234), true); text(canvas, displayMode + " / " + selectionMode, 22, 51, 10, Color.rgb(142, 152, 165), true); button(canvas, w - 220, 18, 62, 38, "UNDO", history.isEmpty() ? Color.rgb(45, 51, 60) : Color.rgb(42, 49, 59)); button(canvas, w - 148, 18, 62, 38, "EXPORT", Color.rgb(244, 162, 97)); button(canvas, w - 76, 18, 58, 38, "AI", Color.rgb(113, 183, 255)); }
    private void drawGrid(Canvas canvas, float w, float h) { float cx = w / 2f, cy = h / 2f - 5; stroke.setColor(Color.rgb(42, 49, 59)); stroke.setStrokeWidth(1f); for (int i = -10; i <= 10; i++) { float y = cy + i * 28; canvas.drawLine(0, y, w, y, stroke); float x = cx + i * 38; canvas.drawLine(x, 76, x + (cx - x) * .75f, h - 138, stroke); } stroke.setColor(Color.rgb(244, 162, 97)); stroke.setStrokeWidth(2f); canvas.drawLine(cx, 92, cx, h - 148, stroke); stroke.setColor(Color.rgb(113, 183, 255)); canvas.drawLine(cx - 150, cy, cx + 150, cy, stroke); text(canvas, "Y", cx + 8, 103, 10, Color.rgb(244, 162, 97), true); text(canvas, "X", cx + 155, cy - 5, 10, Color.rgb(113, 183, 255), true); }
    private void drawObjects(Canvas canvas, float w, float h) { float cx = w / 2f, cy = h / 2f - 5; for (SceneObject object : objects) { if (!object.visible) continue; float px = cx + (object.x * 62 + object.z * 25) * zoom; float py = cy - (object.y * 48 - object.z * 14) * zoom; float size = 52f * Math.abs(object.sx) * zoom; drawShape(canvas, object, px, py, size); } }
    private void drawShape(Canvas canvas, SceneObject object, float x, float y, float size) {
        boolean selected = object.id == selectedId; int base = object.color; boolean wire = displayMode.equals("WIREFRAME") || displayMode.equals("SOLID_WIRE");
        paint.setStyle(Paint.Style.FILL); paint.setColor(base); RectF body = new RectF(x - size / 2, y - size / 2, x + size / 2, y + size / 2);
        if (!displayMode.equals("WIREFRAME")) { if (object.kind == SceneObject.Kind.SPHERE) canvas.drawOval(body, paint); else if (object.kind == SceneObject.Kind.CYLINDER) { canvas.drawRoundRect(new RectF(x - size / 2, y - size * .35f, x + size / 2, y + size * .42f), 8, 8, paint); paint.setColor(adjust(base, 1.2f)); canvas.drawOval(new RectF(x - size / 2, y - size * .48f, x + size / 2, y - size * .22f), paint); } else if (object.kind == SceneObject.Kind.CONE) { Path cone = new Path(); cone.moveTo(x, y-size*.55f); cone.lineTo(x+size*.5f, y+size*.4f); cone.lineTo(x-size*.5f, y+size*.4f); cone.close(); canvas.drawPath(cone, paint); } else { canvas.drawRoundRect(body, 8 + object.bevel * 16, 8 + object.bevel * 16, paint); } }
        if (wire) { stroke.setStyle(Paint.Style.STROKE); stroke.setStrokeWidth(selected ? 2.5f : 1.2f); stroke.setColor(selected ? Color.rgb(244,162,97) : adjust(base, 1.35f)); if (object.kind == SceneObject.Kind.SPHERE) canvas.drawOval(body, stroke); else { canvas.drawRect(body, stroke); canvas.drawLine(body.left, body.top, body.right, body.bottom, stroke); canvas.drawLine(body.right, body.top, body.left, body.bottom, stroke); } }
        if (selected) { stroke.setStyle(Paint.Style.STROKE); stroke.setStrokeWidth(3f); stroke.setColor(Color.rgb(244, 162, 97)); canvas.drawRect(body.left - 8, body.top - 8, body.right + 8, body.bottom + 8, stroke); drawComponents(canvas, object, x, y, size); text(canvas, object.name + "  [" + object.subdivisions + " cuts]", x - size / 2, y + size / 2 + 24, 11, Color.rgb(244, 241, 234), true); }
    }
    private void drawComponents(Canvas canvas, SceneObject object, float x, float y, float size) { stroke.setColor(Color.rgb(255, 224, 138)); stroke.setStrokeWidth(1.5f); if (selectionMode.equals("VERTEX")) { paint.setColor(Color.rgb(255,224,138)); for (int i=0;i<4;i++) canvas.drawCircle(x + (i%2==0?-1:1)*size*.48f, y + (i<2?-1:1)*size*.48f, 4, paint); } else if (selectionMode.equals("EDGE")) { canvas.drawLine(x-size*.48f,y-size*.48f,x+size*.48f,y-size*.48f,stroke); canvas.drawLine(x-size*.48f,y+size*.48f,x+size*.48f,y+size*.48f,stroke); } else if (selectionMode.equals("FACE")) { paint.setColor(Color.argb(80,255,224,138)); canvas.drawRect(x-size*.3f,y-size*.3f,x+size*.3f,y+size*.3f,paint); } }
    private int adjust(int color, float factor) { return Color.rgb(Math.min(255, (int)(Color.red(color) * factor)), Math.min(255, (int)(Color.green(color) * factor)), Math.min(255, (int)(Color.blue(color) * factor))); }
    private void drawBottomBar(Canvas canvas, float w, float h) { paint.setColor(Color.rgb(23, 27, 34)); canvas.drawRect(0, h - 134, w, h, paint); text(canvas, "MALHA", 18, h - 111, 10, Color.rgb(142,152,165), true); button(canvas,18,h-100,88,30,"SÓLIDO",displayMode.equals("SOLID")?Color.rgb(244,162,97):Color.rgb(42,49,59)); button(canvas,112,h-100,104,30,"WIREFRAME",displayMode.equals("WIREFRAME")?Color.rgb(244,162,97):Color.rgb(42,49,59)); button(canvas,222,h-100,112,30,"SÓL.+WIRE",displayMode.equals("SOLID_WIRE")?Color.rgb(244,162,97):Color.rgb(42,49,59)); button(canvas,340,h-100,72,30,"OBJ",selectionMode.equals("OBJECT")?Color.rgb(113,183,255):Color.rgb(42,49,59)); button(canvas,418,h-100,72,30,"VERT",selectionMode.equals("VERTEX")?Color.rgb(113,183,255):Color.rgb(42,49,59)); button(canvas,496,h-100,72,30,"EDGE",selectionMode.equals("EDGE")?Color.rgb(113,183,255):Color.rgb(42,49,59)); button(canvas,574,h-100,72,30,"FACE",selectionMode.equals("FACE")?Color.rgb(113,183,255):Color.rgb(42,49,59)); text(canvas,"FERRAMENTAS",18,h-76,10,Color.rgb(142,152,165),true); String[] tools={"EXTRUDE","INSET","BEVEL","SUBDIV","MIRROR","TRIANG","SMOOTH"}; for(int i=0;i<tools.length;i++) button(canvas,18+i*86,h-66,80,28,tools[i],Color.rgb(42,49,59)); button(canvas,w-286,h-66,82,28,"MOVER",mode.equals("MOVE")?Color.rgb(244,162,97):Color.rgb(42,49,59)); button(canvas,w-196,h-66,82,28,"RODAR",mode.equals("ROTATE")?Color.rgb(244,162,97):Color.rgb(42,49,59)); button(canvas,w-106,h-66,88,28,"ESCALA",mode.equals("SCALE")?Color.rgb(244,162,97):Color.rgb(42,49,59)); }
    private void button(Canvas canvas,float x,float y,float width,float height,String label,int color) { paint.setColor(color); canvas.drawRoundRect(new RectF(x,y,x+width,y+height),8,8,paint); int fg=(color==Color.rgb(244,162,97)||color==Color.rgb(113,183,255)||color==Color.rgb(182,232,120))?Color.rgb(16,19,24):Color.rgb(244,241,234); text(canvas,label,x+8,y+19,9,fg,true); }
    private void text(Canvas canvas,String value,float x,float y,float size,int color,boolean bold) { paint.setStyle(Paint.Style.FILL); paint.setColor(color); paint.setTextSize(size); paint.setTypeface(bold?android.graphics.Typeface.DEFAULT_BOLD:android.graphics.Typeface.DEFAULT); canvas.drawText(value,x,y,paint); }

    @Override public boolean onTouchEvent(MotionEvent event) { float x=event.getX(),y=event.getY(); if(event.getAction()==MotionEvent.ACTION_DOWN){downX=x;downY=y;downAt=System.currentTimeMillis();return true;} if(event.getAction()==MotionEvent.ACTION_MOVE){yaw+=(x-downX)*.003f;pitch=clamp(pitch+(y-downY)*.003f,-.8f,.8f);downX=x;downY=y;invalidate();return true;} if(event.getAction()==MotionEvent.ACTION_UP){if(System.currentTimeMillis()-downAt<280&&Math.abs(x-downX)<18&&Math.abs(y-downY)<18)handleTap(x,y);return true;} return true; }
    private void handleTap(float x,float y) { float h=getHeight(),w=getWidth(); if(y<78){if(x>w-155&&x<=w-76)host.exportScene();else if(x>w-76)host.openAi();else if(x>w-220)undo();invalidate();return;} if(y>h-134){ if(y<h-86){ if(x<105)setDisplayMode("SOLID"); else if(x<220)setDisplayMode("WIREFRAME"); else if(x<338)setDisplayMode("SOLID_WIRE"); else if(x<414)setSelectionMode("OBJECT"); else if(x<492)setSelectionMode("VERTEX"); else if(x<570)setSelectionMode("EDGE"); else setSelectionMode("FACE"); } else { if(x<84)addPrimitive(SceneObject.Kind.CUBE); else if(x<172)addPrimitive(SceneObject.Kind.SPHERE); else if(x<258)addPrimitive(SceneObject.Kind.CYLINDER); else if(x<344)addPrimitive(SceneObject.Kind.CONE); else if(x<430)meshOperation("EXTRUDE"); else if(x<516)meshOperation("INSET"); else if(x<602)meshOperation("BEVEL"); else if(x<688)meshOperation("SUBDIVIDE"); else if(x<774)meshOperation("MIRROR"); else if(x<860)meshOperation("TRIANGULATE"); else if(x<946)meshOperation("SMOOTH"); else if(x>w-300&&x<w-205)setMode("MOVE"); else if(x<w-110)setMode("ROTATE"); else setMode("SCALE"); } return; } float cx=w/2f,cy=h/2f-5,best=55f,bestDistance=Float.MAX_VALUE; for(SceneObject object:objects){float px=cx+(object.x*62+object.z*25)*zoom,py=cy-(object.y*48-object.z*14)*zoom,distance=(float)Math.hypot(x-px,y-py);if(distance<best&&distance<bestDistance){selectedId=object.id;bestDistance=distance;}} invalidate(); }
}
