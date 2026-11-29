package ai.amatch.threed;

import android.graphics.Color;

public final class SceneObject {
    public enum Kind { CUBE, SPHERE, CYLINDER, CONE }
    public final int id;
    public final Kind kind;
    public String name;
    public float x, y, z;
    public float rx, ry, rz;
    public float sx = 1f, sy = 1f, sz = 1f;
    public int color;
    public boolean visible = true;
    public int subdivisions = 0;
    public boolean triangulated = false;
    public boolean smooth = false;
    public float bevel = 0f;
    public float extrusion = 0f;

    public SceneObject(int id, Kind kind, String name, float x, float y, float z, int color) {
        this.id = id; this.kind = kind; this.name = name; this.x = x; this.y = y; this.z = z; this.color = color;
    }

    public SceneObject copy(int newId) {
        SceneObject copy = new SceneObject(newId, kind, name + " copy", x + .25f, y, z, color);
        copy.rx = rx; copy.ry = ry; copy.rz = rz; copy.sx = sx; copy.sy = sy; copy.sz = sz; copy.visible = visible;
        copy.subdivisions = subdivisions; copy.triangulated = triangulated; copy.smooth = smooth; copy.bevel = bevel; copy.extrusion = extrusion;
        return copy;
    }

    public static int palette(int index) {
        int[] colors = { Color.rgb(244, 162, 97), Color.rgb(113, 183, 255), Color.rgb(182, 232, 120), Color.rgb(255, 107, 122), Color.rgb(196, 155, 255) };
        return colors[Math.floorMod(index, colors.length)];
    }
}
