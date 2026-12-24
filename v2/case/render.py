"""Pictures of the case, saved in v2/case/images. Electronics are simple stand-ins. The eyes are left for you to add.

Run:  blender -b --python-exit-code 1 -P v2/case/render.py -- [right left inside exploded back]
"""
import math, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE)); sys.dont_write_bytecode = True
import bpy
from mathutils import Vector
import case, front_test as ft
from params import *

VIEWS = {"right": ((215, -330, 190), (0, 34, 48), 60), "left": ((-265, -300, 175), (-18, 34, 46), 56),
         "inside": ((-105, 370, 185), (-6, 34, 49), 60), "exploded": ((-430, -405, 335), (-4, 80, 40), 70),
         "back": ((150, 420, 75), (0, 45, 46), 64)}


def mat(name, c, rough=.55, coat=0):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*c, 1); b.inputs["Roughness"].default_value = rough
    b.inputs["Coat Weight"].default_value = coat; return m


def paint(o, m):
    o.data.materials.clear(); o.data.materials.append(m)
    for p in o.data.polygons: p.material_index = 0
    o.data.shade_smooth_by_angle(math.radians(30)) if hasattr(o.data, "shade_smooth_by_angle") else None


def scene(view):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    pink, red = mat("pink", (.87, .30, .38)), mat("red", (.62, .03, .05))
    grey, black, glass = mat("grey", (.35, .35, .38)), mat("black", (.02, .02, .022)), mat("glass", (.006, .006, .008), .12, 1)
    blue, brass, green = mat("blue", (.03, .10, .28)), mat("brass", (.7, .48, .12), .3), mat("green", (.03, .3, .16))
    P, B, X = case.make_all(), ft.board_dummy(), case.extras()
    for n, o in P.items(): paint(o, red if n in case.RED else grey if "bracket" in n else pink)
    for n, o in B.items(): paint(o, glass if n == "glass" else black if n in ("USB plug", "header") else brass if "post" in n else grey if n in ("LCD", "USB socket", "SD slot") or "button" in n else blue)
    paint(X["light sensor"], green); paint(X["sensor plugs"], black); paint(X["speaker"], black)
    low = min(v.co.z for v in P["Left foot"].data.vertices)
    shift = lambda names, d: [setattr(o, "location", Vector(d)) for k, o in {**P, **B, **X}.items() if k in names]
    if view == "inside":
        P["Back"].hide_render = True
    if view == "exploded":
        bpy.data.objects.remove(B.pop("USB plug"))
        shift(list(B), (0, 95, 0)); shift(["Left bracket", "Right bracket"], (0, 125, 0)); shift(["Back"], (0, 165, 0))
        shift(["Left arm"], (-38, 0, 0)); shift(["Right arm"], (38, 0, 0))
        shift([n for n in P if "foot" in n or n == "Back bar"], (0, 0, -34)); shift(["Speaker holder"], (0, 95, 0)); shift(["speaker"], (-14, 95, 0))
        shift(["light sensor", "sensor plugs"], (0, 0, 42)); low -= 34
    else:
        c = bpy.data.curves.new("cable", "CURVE"); c.dimensions = "3D"; c.bevel_depth = 2.0; c.bevel_resolution = 6
        s = c.splines.new("BEZIER"); y, z, x = GLASS_Y + USB_DEPTH, GLASS_Z, USB_MOUTH_U - PLUG_L
        pts = [((x + 1, y, z), (x - 14, y, z)), ((x - 32, y + 30, low + 2), (x - 32, y + 55, low + 2)), ((x - 5, y + 190, low + 2), (x + 40, y + 230, low + 2))]
        s.bezier_points.add(2)
        for q, (co, h) in zip(s.bezier_points, pts):
            q.co = co; q.handle_right = h; q.handle_left = tuple(2 * a - b for a, b in zip(co, h))
        o = bpy.data.objects.new("cable", c); bpy.context.collection.objects.link(o); c.materials.append(black)
    floor = ft.box(-3000, 3000, -3000, 3000, low - 2, low); paint(floor, mat("desk", (.80, .79, .77), .7))
    w = bpy.data.worlds.new("w"); sc = bpy.context.scene; sc.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (.93, .95, 1, 1); w.node_tree.nodes["Background"].inputs[1].default_value = .42
    loc, target, lens = VIEWS[view]
    back = 1 if view in ("inside", "back") else -1
    for p, e, sz in (((-260, back * 300, 420), 1.5e6, 260), ((330, back * 200, 260), .5e6, 300)):
        l = bpy.data.lights.new("l", "AREA"); l.energy = e; l.size = sz; o = bpy.data.objects.new("l", l); o.location = p
        o.rotation_euler = (Vector((0, 30, 40)) - Vector(p)).to_track_quat("-Z", "Y").to_euler(); bpy.context.collection.objects.link(o)
    c = bpy.data.cameras.new("c"); c.lens = lens; c.clip_end = 9000; o = bpy.data.objects.new("c", c); o.location = loc
    o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler(); bpy.context.collection.objects.link(o)
    sc.camera = o; sc.render.engine = "CYCLES"; sc.cycles.samples = 48; sc.cycles.use_denoising = True
    try:
        pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "METAL"; pr.get_devices()
        for d in pr.devices: d.use = True
        sc.cycles.device = "GPU"
    except Exception:
        sc.cycles.device = "CPU"
    sc.render.resolution_x, sc.render.resolution_y = 1400, 1050; sc.view_settings.view_transform = "Standard"
    sc.render.filepath = str(HERE / "images" / f"{view}.png"); bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    (HERE / "images").mkdir(exist_ok=True)
    for v in (sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else VIEWS):
        scene(v)
