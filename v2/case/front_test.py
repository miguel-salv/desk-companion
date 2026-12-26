"""Builds front-test.3mf: the lower front of the v2 case plus its two brackets, to check against the real board.

Run:  blender -b --python-exit-code 1 -P v2/case/front_test.py
Prints face down, no supports. Outside corners are left square; the real case will have v1's rounded ones.
"""
import math, sys, zipfile
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.dont_write_bytecode = True
import bpy, bmesh
from mathutils import Matrix
from params import *

MIC_Y = GLASS_Y + PCB_BACK + 1.5     # just behind the circuit board
SIDE_D = 8.0         # how far back the side walls, floor and glass rim reach
TOP = GLASS_Z + POST_W + POST_R + 1.5


def obj(name, bm):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    return o


def loft(name, a, b):
    """Solid between two matching rings of points."""
    bm = bmesh.new()
    va, vb = [bm.verts.new(p) for p in a], [bm.verts.new(p) for p in b]
    bm.faces.new(va); bm.faces.new(vb[::-1])
    for i in range(len(a)):
        j = (i + 1) % len(a); bm.faces.new((va[i], vb[i], vb[j], va[j]))
    return obj(name, bm)


def box(x0, x1, y0, y1, z0, z1):
    r = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
    return loft("box", [(x, y0, z) for x, z in r], [(x, y1, z) for x, z in r])


def rrect(w, h, r, n=12):
    out = []
    for cx, cz, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for i in range(n + 1):
            a = math.radians(a0 + 90 * i / n)
            out.append((cx * (w / 2 - r) + r * math.cos(a), cz * (h / 2 - r) + r * math.sin(a)))
    return out


def plate(w, h, r, y0, y1, grow=0.0):
    """Rounded rectangle centred on the glass, from y0 to y1. grow makes the y0 end bigger."""
    a, b = rrect(w + 2 * grow, h + 2 * grow, r + grow), rrect(w, h, r)
    return loft("plate", [(x, y0, z + GLASS_Z) for x, z in a], [(x, y1, z + GLASS_Z) for x, z in b])


def cyl(p, axis, r, length, n=48):
    ring = [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n)) for i in range(n)]
    if axis == "y":
        f = lambda a, b, t: (p[0] + a, p[1] + t, p[2] + b)
    elif axis == "x":
        f = lambda a, b, t: (p[0] + t, p[1] + a, p[2] + b)
    else:
        f = lambda a, b, t: (p[0] + a, p[1] + b, p[2] + t)
    return loft("cyl", [f(a, b, 0) for a, b in ring], [f(a, b, length) for a, b in ring])


def boolean(a, others, op):
    for o in others:
        m = a.modifiers.new("b", "BOOLEAN"); m.operation = op; m.solver = "MANIFOLD"; m.object = o
        dg = bpy.context.evaluated_depsgraph_get()
        me = bpy.data.meshes.new_from_object(a.evaluated_get(dg))
        a.modifiers.clear(); a.data = me
        bpy.data.objects.remove(o)
    return a


def post_spots():
    return [(s * HOLES_W / 2, GLASS_Z + t * POST_W) for s in (-1, 1) for t in (-1, 1)]


def front_adds():
    """Glass rim and bracket posts. Shared with case.py."""
    W = IN_X + .5
    rim_w, rim_h = GLASS_W + 2 * GLASS_CLEAR, GLASS_H + 2 * GLASS_CLEAR
    rim_back = GLASS_Y + GLASS_T + 1.2
    rim = box(-W, W, WALL - .5, rim_back, GLASS_Z - rim_h / 2 - 1.6, GLASS_Z + rim_h / 2 + 1.6)
    boolean(rim, [plate(rim_w, rim_h, GLASS_R + GLASS_CLEAR, WALL, rim_back + 1)], "DIFFERENCE")
    return [rim] + [cyl((x, WALL - .5, z), "y", POST_R, STRAP_Y - WALL + .5) for x, z in post_spots()]


def front_cuts():
    """Screen opening, USB opening, screw holes and button holes. Shared with case.py."""
    W = BODY_W / 2
    usb_y, usb_z = GLASS_Y + USB_DEPTH, GLASS_Z + USB_W
    cut = [plate(OPEN_W, OPEN_H, 1.5, -.01, 1.0, grow=1.01), plate(OPEN_W, OPEN_H, 1.5, .5, WALL + 1),
           box(-W - 1, -IN_X + 1, usb_y - USB_SLOT_H / 2, usb_y + USB_SLOT_H / 2, usb_z - USB_SLOT_W / 2, usb_z + USB_SLOT_W / 2)]
    cut += [cyl((x, WALL + 1, z), "y", SCREW_PILOT / 2, STRAP_Y) for x, z in post_spots()]
    cut += [cyl((BUTTON_U[n], GLASS_Y + BUTTON_DEPTH, -1), "z", BUTTON_HOLE / 2, WALL + 2) for n in ("RESET", "BOOT")]
    cut += [cyl((-W - 1, MIC_Y, GLASS_Z + MIC[1] + k * MIC_HOLE_GAP), "x", MIC_HOLE / 2, WALL + 2, 24) for k in (-1, 0, 1)]
    return cut


def make_front():
    W = BODY_W / 2
    a = box(-W, W, 0, WALL, 0, TOP)
    usb_y, usb_z = GLASS_Y + USB_DEPTH, GLASS_Z + USB_W
    btn_y = GLASS_Y + BUTTON_DEPTH
    add = [box(-W, -IN_X, 1, SIDE_D, 0, TOP), box(IN_X, W, 1, SIDE_D, 0, TOP), box(-W, W, 1, SIDE_D, 0, WALL),
           box(-W, -IN_X, 1, usb_y + USB_SLOT_H / 2 + 4, usb_z - USB_SLOT_W / 2 - 5, GLASS_Z + MIC[1] + MIC_HOLE_GAP + 5),
           box(BUTTON_U["RESET"] - 6, BUTTON_U["BOOT"] + 6, 1, btn_y + 5, 0, WALL)]
    boolean(a, add + front_adds(), "UNION")
    a = boolean(a, front_cuts(), "DIFFERENCE"); a.name = "Front test"
    return a


def make_bracket(side=-1):
    x, e = side * HOLES_W / 2, POST_W + 2.7
    y0, y1 = STRAP_Y - 1, STRAP_Y + STRAP_T + 1         # cuts go right through
    edge = x + side * STRAP_W / 2                       # outer edge, notched so the USB plug clears it
    if side > 0:
        a = box(x - STRAP_W / 2, x + STRAP_W / 2, STRAP_Y, STRAP_Y + STRAP_T, GLASS_Z - e, GLASS_Z + e)
        cut = [box(edge - 3, edge + 1, y0, y1, GLASS_Z - 9, GLASS_Z + 9)]
    else:
        # The microphone and battery notches meet, and would cut a straight strap in two. So an arm goes around the outside of the microphone.
        g, inner = NOTCH_CLEAR, x + STRAP_W / 2
        m0, m1, mic = MIC[1] + MIC_PATH[2] - g, MIC[1] + MIC_PATH[3] + g, MIC[0] + MIC_PATH[0] - g   # microphone notch: bottom, top, outer side
        out, top = mic - ARM_W, m1 + 1.7                # the arm's outer edge, and where it starts to slope back
        ring = [(edge, -e), (inner, -e), (inner, e), (edge, e), (edge, top + edge - out), (out, top),
                (out, 9), (edge + 3, 9), (edge + 3, -9), (edge, -9)]
        slab = lambda pts, a, b: loft("slab", [(u, a, GLASS_Z + w) for u, w in pts], [(u, b, GLASS_Z + w) for u, w in pts])
        a = slab(ring, STRAP_Y, STRAP_Y + STRAP_T)
        mu, mw = (mic + inner + 1) / 2, (m0 + m1) / 2
        socket = box(RTC_SOCKET[0] - g, inner + 1, y0, y1, GLASS_Z + RTC_SOCKET[2] - g, GLASS_Z + RTC_SOCKET[3] + g)
        boolean(socket, [cyl((x, y0 - 1, GLASS_Z + HOLES_H / 2), "y", SCREW_RING / 2, STRAP_T + 4)], "DIFFERENCE")
        cut = [slab([(mu + p, mw + q) for p, q in rrect(inner + 1 - mic, m1 - m0, .8)], y0, y1), socket]
    cut += [cyl((x, STRAP_Y - 1, GLASS_Z + z), "y", SCREW_CLEAR / 2, STRAP_T + 2)
            for z in (-POST_W, -HOLES_H / 2, HOLES_H / 2, POST_W)]
    a = boolean(a, cut, "DIFFERENCE"); a.name = "Left bracket" if side < 0 else "Right bracket"
    return a


def board_dummy():
    """Simple stand-in for the board, only used to check the fit."""
    b = lambda u0, u1, w0, w1, d0, d1: box(u0, u1, GLASS_Y + d0, GLASS_Y + d1, GLASS_Z + w0, GLASS_Z + w1)
    parts = {"glass": plate(GLASS_W, GLASS_H, GLASS_R, GLASS_Y, GLASS_Y + GLASS_T),
             "LCD": b(*LCD, GLASS_T, LCD_BACK), "PCB": b(*PCB, LCD_BACK, PCB_BACK),
             "USB socket": b(USB_MOUTH_U, USB_MOUTH_U + 8.2, -4.4, 4.4, PCB_BACK, PCB_BACK + 3.2),
             "header": b(*HEADER, PCB_BACK, BOARD_D), "SD slot": b(*SD_SLOT, PCB_BACK, PCB_BACK + 2),
             "microphone and its sound path": b(MIC[0] + MIC_PATH[0], MIC[0] + MIC_PATH[1], MIC[1] + MIC_PATH[2], MIC[1] + MIC_PATH[3], PCB_BACK, PCB_BACK + 12),
             "clock battery socket and plug": b(*RTC_SOCKET, PCB_BACK, PCB_BACK + 12),
             "USB plug": b(USB_MOUTH_U - PLUG_L, USB_MOUTH_U, USB_W - PLUG_W / 2, USB_W + PLUG_W / 2,
                           USB_DEPTH - PLUG_H / 2, USB_DEPTH + PLUG_H / 2)}
    for i, (s, t) in enumerate((s, t) for s in (-1, 1) for t in (-1, 1)):
        parts[f"mounting post {i + 1}"] = cyl((s * HOLES_W / 2, GLASS_Y + PCB_BACK, GLASS_Z + t * HOLES_H / 2), "y", 2.0, BOARD_D - PCB_BACK)
    for n, u in BUTTON_U.items():
        parts[f"{n} button"] = b(u - 2.2, u + 2.2, BUTTON_TIP_W, BUTTON_TIP_W + 3, PCB_BACK, PCB_BACK + 2)
    return parts


def volume(o):
    bm = bmesh.new(); bm.from_mesh(o.data); v = bm.calc_volume(); bm.free(); return v


def problems(o):
    bm = bmesh.new(); bm.from_mesh(o.data)
    bad = sum(not e.is_manifold for e in bm.edges); seen, shells = set(), 0
    for v in bm.verts:
        if v in seen: continue
        shells += 1; st = [v]
        while st:
            q = st.pop()
            if q in seen: continue
            seen.add(q); st += [e.other_vert(q) for e in q.link_edges]
    bm.free(); return bad, shells


def copy(o):
    c = o.copy(); c.data = o.data.copy(); bpy.context.collection.objects.link(c); return c


def overlap(a, b):
    c = boolean(copy(a), [copy(b)], "INTERSECT"); v = abs(volume(c)); bpy.data.objects.remove(c); return v


def write_3mf(path, items):
    """items: (object, matrix that places it on the bed, extra bed offsets)"""
    res, build = [], []
    for i, (o, m, places) in enumerate(items, 1):
        bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(m)
        bmesh.ops.dissolve_degenerate(bm, dist=1e-3, edges=bm.edges)      # drop microscopic edges
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.verts.index_update()
        assert all(e.is_manifold for e in bm.edges), f"{o.name}: exported shape is not closed"
        v = "".join('<vertex x="%.5f" y="%.5f" z="%.5f"/>' % tuple(p.co) for p in bm.verts)
        t = "".join('<triangle v1="%d" v2="%d" v3="%d"/>' % tuple(q.index for q in f.verts) for f in bm.faces)
        bm.free()
        res.append(f'<object id="{i}" name="{o.name}" type="model"><mesh><vertices>{v}</vertices><triangles>{t}</triangles></mesh></object>')
        build += [f'<item objectid="{i}" transform="1 0 0 0 1 0 0 0 1 {x} {y} 0"/>' for x, y in places]
    model = ('<?xml version="1.0" encoding="UTF-8"?><model unit="millimeter" xml:lang="en-US" '
             'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02"><resources>' + "".join(res)
             + "</resources><build>" + "".join(build) + "</build></model>")
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", '<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>')
        z.writestr("_rels/.rels", '<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
        z.writestr("3D/3dmodel.model", model)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    front, left, right = make_front(), make_bracket(-1), make_bracket(1)
    ok = True
    for o in (front, left, right):
        bad, shells = problems(o); d = o.dimensions
        lo = [min(v.co[k] for v in o.data.vertices) for k in range(3)]; hi = [max(v.co[k] for v in o.data.vertices) for k in range(3)]
        print(f"{o.name}: {hi[0]-lo[0]:.1f} x {hi[2]-lo[2]:.1f} x {hi[1]-lo[1]:.1f} mm, {volume(o)/1000:.1f} cm3, open edges {bad}, pieces {shells}")
        ok &= bad == 0 and shells == 1
    for n, p in board_dummy().items():
        for o in (front, left, right):
            v = overlap(o, p)
            if v > 1e-3:
                ok = False; print(f"OVERLAP {o.name} / {n}: {v:.3f} mm3")
    for o in (left, right):
        v = overlap(front, o)
        if v > 1e-3:
            ok = False; print(f"OVERLAP Front test / {o.name}: {v:.3f} mm3")
    print("Fit check against the stand-in board:", "clear" if ok else "PROBLEM")
    down = Matrix.Rotation(math.radians(90), 4, "X")            # front face onto the bed
    flat = lambda s: down @ Matrix.Translation((-s * HOLES_W / 2, -STRAP_Y, 0))
    write_3mf(HERE / "front-test.3mf", [(front, down, [(118, 170)]), (left, flat(-1), [(180, 170)]), (right, flat(1), [(192, 170)])])
    return ok


if __name__ == "__main__":
    if not main():
        sys.exit(1)
