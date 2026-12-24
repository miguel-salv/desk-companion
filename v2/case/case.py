"""Builds the v2 case: case.3mf (body, back, brackets, speaker holder, arms, back bar) and feet.3mf.

Run:  blender -b --python-exit-code 1 -P v2/case/case.py
The arms and feet are v1's own shapes, scaled. Sizes come from params.py.
"""
import math, re, sys, zipfile
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.dont_write_bytecode = True
import bpy, bmesh
from mathutils import Matrix, Vector
from params import *
import front_test as ft
from front_test import box, loft, cyl, boolean, obj, rrect

V1 = HERE.parents[1] / "v1/case/kirby.3mf"
MID_Z = BODY_H / 2
LIP_Y = BODY_D - LID_LIP[0] / 2           # middle of the lid lip, front to back
RED = ("Left foot", "Right foot")


def ring(inset, y, r):
    return [(x, y, z + MID_Z) for x, z in rrect(BODY_W - 2 * inset, BODY_H - 2 * inset, max(r, .02), 8)]


def stack(name, rings):
    """Solid through a series of matching rings."""
    bm = bmesh.new()
    vs = [[bm.verts.new(p) for p in r] for r in rings]
    bm.faces.new(vs[0]); bm.faces.new(vs[-1][::-1])
    for a, b in zip(vs, vs[1:]):
        for i in range(len(a)):
            j = (i + 1) % len(a); bm.faces.new((a[i], b[i], b[j], a[j]))
    return obj(name, bm)


def rounded_block(y_round, y_flat):
    """Body outline whose y_round end has v1's rounded edge."""
    s = 1 if y_flat > y_round else -1
    rings = []
    for k in range(9):
        a = math.radians(90 * k / 8)
        inset = CORNER_R * (1 - math.sin(a))
        rings.append(ring(inset, y_round + s * CORNER_R * (1 - math.cos(a)), CORNER_R - inset))
    return stack("block", rings + [ring(0, y_flat, CORNER_R)])


def prism_x(x0, x1, yz):
    return loft("prism", [(x0, y, z) for y, z in yz], [(x1, y, z) for y, z in yz])


def grille_spots():
    out, p = [], GRILLE_PITCH
    for j in range(-9, 10):
        for i in range(-9, 10):
            y, z = (i + (j % 2) / 2) * p, j * p * math.sqrt(3) / 2
            if math.hypot(y, z) <= GRILLE_R:
                out.append((y, z))
    return out


def limb_pins():
    """name -> (axis, hole centres on the case's outer surface)"""
    m = BODY_D / 2
    arm, foot = [(m + 1.5, 79.0), (m + 1.5, 91.0)], [(m + FEET_SHIFT - 3,), (m + FEET_SHIFT + 6,)]
    out = {}
    for s, n in ((-1, "Left"), (1, "Right")):
        out[f"{n} arm"] = ("x", s, [(s * BODY_W / 2, y, z) for y, z in arm])
        out[f"{n} foot"] = ("z", -1, [(s * 38.0, y, 0) for y, in foot])
    out["Back bar"] = ("z", -1, [(s * 12.0, BACK_BAR[2], 0) for s in (-1, 1)])
    return out


def pin_cut(axis, sign, p, wall, limb):
    a, b = -sign * wall, sign * limb                 # from inside the case to inside the limb
    lo, hi = min(a, b), max(a, b)
    q = (p[0] + lo, p[1], p[2]) if axis == "x" else (p[0], p[1], p[2] + lo)
    return cyl(q, axis, PIN_HOLE / 2, hi - lo, 24)


def make_body():
    a = rounded_block(0, BODY_D)
    a = boolean(a, [stack("cavity", [ring(WALL, y, CORNER_R - WALL) for y in (WALL, BODY_D + 1)])], "DIFFERENCE")
    add = ft.front_adds()
    w, h = SENSOR_RAIL; top = BODY_H - WALL
    y0, y1 = SENSOR_Y - SENSOR[1] / 2, SENSOR_Y + SENSOR[1] / 2
    for s in (-1, 1):                                # sensor rails, with a sloped start so they print without supports
        x = s * SENSOR_HOLES[0] / 2
        add.append(prism_x(x - w / 2, x + w / 2, [(y0 - h - .5, top + .5), (y0, top - h), (y1, top - h), (y1, top + .5)]))
    boolean(a, add, "UNION")
    cut = ft.front_cuts()
    for s in (-1, 1):
        x0 = IN_X - 1 if s > 0 else -BODY_W / 2 - 1
        cut += [cyl((x0, SPK_Y + y, SPK_Z + z), "x", GRILLE_HOLE / 2, WALL + 2, 20) for y, z in grille_spots()]
        cut.append(cyl((s * LID_SCREW_X, LIP_Y, -1), "z", SCREW_CLEAR / 2, WALL + 2, 24))
        cut += [cyl((s * SENSOR_HOLES[0] / 2, SENSOR_Y + t * SENSOR_HOLES[1] / 2, top - h - 1), "z", SCREW_PILOT / 2, h + 2.2, 24)
                for t in (-1, 1)]
    cut.append(cyl((0, SENSOR_Y, top - 1), "z", SENSOR_OPENING / 2, WALL + 2))
    r = LID_CLIP + .3                                # groove for the lid's clip
    cut.append(prism_x(-31, 31, [(LIP_Y - r - .5, top - LID_LIP[2]), (LIP_Y, top - LID_LIP[2] + r), (LIP_Y + r + .5, top - LID_LIP[2])]))
    for axis, sign, spots in limb_pins().values():
        cut += [pin_cut(axis, sign, p, WALL + 1, 1) for p in spots]
    a = boolean(a, cut, "DIFFERENCE"); a.name = "Body"
    return a


def make_lid():
    L, T, G = LID_LIP
    a = rounded_block(BODY_D + LID_T, BODY_D)
    out, inn = WALL + G, WALL + G + T
    boolean(a, [stack("lip", [ring(out, y, .8) for y in (BODY_D - L, BODY_D + 1)])], "UNION")
    boolean(a, [stack("recess", [ring(inn, y, .5) for y in (BODY_D - L - 1, BODY_D + LID_T / 2)])], "DIFFERENCE")
    add = []
    for s in (-1, 1):                                # blocks the two screws bite into
        x = s * LID_SCREW_X
        y0, y1, y2 = BODY_D - L + .2, BODY_D - .2, BODY_D + LID_T - 1
        z0, z1, z2 = WALL + .1, WALL + G + .2, WALL + 7
        add.append(prism_x(x - 4, x + 4, [(y0, z0), (y1, z0), (y1, z1), (y2, z1), (y2, z2), (y0, z2)]))
    z = BODY_H - WALL - G; c = LID_CLIP
    add.append(prism_x(-30, 30, [(LIP_Y - c - .3, z - .3), (LIP_Y, z + c), (LIP_Y + c + .3, z - .3)]))
    boolean(a, add, "UNION")
    a = boolean(a, [cyl((s * LID_SCREW_X, LIP_Y, WALL - 1), "z", SCREW_PILOT / 2, 7, 24) for s in (-1, 1)], "DIFFERENCE")
    a.name = "Back"
    return a


def make_speaker_holder():
    """Small block with a pocket, big enough to cover the sound holes. If the speaker is a different size, only this part changes."""
    l, h = SPK_L + 2 * SPK_CLEAR, SPK_H + 2 * SPK_CLEAR
    ol, oh, lip = max(28.0, l + 5), max(27.0, h + 5), 1.0
    b = lambda dl, dh, x0, x1: box(x0, x1, SPK_Y - dl / 2, SPK_Y + dl / 2, SPK_Z - dh / 2, SPK_Z + dh / 2)
    x1 = IN_X - .05
    a = b(ol, oh, x1 - lip - SPK_T, x1)
    pegs = [s * 12.0 for s in (-1, 1)] if l / 2 + 2.2 < 12 else []
    boolean(a, [cyl((x1 - .5, SPK_Y + y, SPK_Z), "x", GRILLE_HOLE / 2 - .15, 2.0, 20) for y in pegs], "UNION")
    a = boolean(a, [b(l, h, x1 - lip - SPK_T - 1, x1 - lip), b(l - 2, h - 2, x1 - 3, x1 + 1)], "DIFFERENCE")
    a.name = "Speaker holder"
    return a


def make_limbs():
    """v1's arms and feet, scaled, with holes for the alignment pins."""
    t = zipfile.ZipFile(V1).read("3D/Objects/Kirby.stl_20.model").decode()
    bm = bmesh.new()
    vs = [bm.verts.new(tuple(map(float, m))) for m in re.findall(r'<vertex x="([^"]+)" y="([^"]+)" z="([^"]+)"', t)]
    for m in re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"', t):
        bm.faces.new([vs[int(i)] for i in m])
    groups, seen = [], set()
    for v in vs:
        if v in seen: continue
        st, g = [v], []
        while st:
            q = st.pop()
            if q in seen: continue
            seen.add(q); g.append(q); st += [e.other_vert(q) for e in q.link_edges]
        groups.append(g)
    out, s = {}, (SX + SZ) / 2
    for g in groups:
        lo = [min(v.co[k] for v in g) for k in range(3)]; hi = [max(v.co[k] for v in g) for k in range(3)]
        if lo[0] < -39 and hi[0] > 39: continue      # the body
        name = ("Left " if hi[0] < 0 else "Right ") + ("arm" if lo[2] > 0 else "foot")
        ym = (lo[1] + hi[1]) / 2; mid = BODY_D / 2 + (FEET_SHIFT if "foot" in name else 0); new = bmesh.new()
        at = {v: new.verts.new((v.co.x * SX, ym + mid + (v.co.y - ym) * s, (v.co.z + 41.047) * SZ)) for v in g}
        for f in {f for v in g for f in v.link_faces}:
            new.faces.new([at[v] for v in f.verts])
        out[name] = obj(name, new)
    bm.free(); assert len(out) == 4, out.keys()
    for n in out:                                    # trim the glued faces to fit the case's rounded edges
        o = rounded_block(0, BODY_D); g = .05
        for v in o.data.vertices:
            v.co.x *= 1 + 2 * g / BODY_W; v.co.z = MID_Z + (v.co.z - MID_Z) * (1 + 2 * g / BODY_H)
        out[n] = boolean(out[n], [o], "DIFFERENCE")
    drop = min(v.co.z for v in out["Left foot"].data.vertices)
    w, d, y = BACK_BAR
    outline = [(a, y + b) for a, b in rrect(w, d, d / 2 - .1)]
    out["Back bar"] = loft("Back bar", [(a, b, drop) for a, b in outline], [(a, b, 0) for a, b in outline])
    for n, (axis, sign, spots) in limb_pins().items():
        out[n] = boolean(out[n], [pin_cut(axis, sign, p, 1, 4) for p in spots], "DIFFERENCE")
    return out


def make_all():
    P = {"Body": make_body(), "Back": make_lid(), "Left bracket": ft.make_bracket(-1), "Right bracket": ft.make_bracket(1),
         "Speaker holder": make_speaker_holder(), **make_limbs()}
    for n, o in P.items():
        o.name = n
    return P


def extras():
    """Stand-ins for the other bought parts."""
    w, d, t = SENSOR; top = BODY_H - WALL; h = SENSOR_RAIL[1]
    x1 = IN_X - 1.1
    return {"light sensor": box(-w / 2, w / 2, SENSOR_Y - d / 2, SENSOR_Y + d / 2, top - h - 1.65, top - h - .05),
            "sensor plugs": box(-3, 3, SENSOR_Y - d / 2, SENSOR_Y + d / 2, top - h - .05, top - .3),
            "speaker": box(x1 - SPK_T, x1, SPK_Y - SPK_L / 2, SPK_Y + SPK_L / 2, SPK_Z - SPK_H / 2, SPK_Z + SPK_H / 2)}


def turn(o, m):
    c = ft.copy(o); c.data.transform(m); return c


def size(o, m=Matrix()):
    v = [m @ p.co for p in o.data.vertices]
    return [min(p[k] for p in v) for k in range(3)], [max(p[k] for p in v) for k in range(3)]


def down(n):
    """Turns each part to its printing position."""
    R = lambda deg, ax: Matrix.Rotation(math.radians(deg), 4, ax)
    if n == "Body": return R(90, "X")
    if n == "Back": return R(-90, "X")
    if "bracket" in n: return R(90, "X")
    if n == "Left arm": return R(90, "Y")
    if n in ("Right arm", "Speaker holder"): return R(-90, "Y")
    return Matrix()


def hanging(o, m, skip=.05):
    """Area in mm2 that hangs flatter than 45 degrees, more than skip mm above the bed."""
    bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(m); bm.normal_update()
    z0 = min(v.co.z for v in bm.verts)
    a = sum(f.calc_area() for f in bm.faces if f.normal.z < -.72 and max(v.co.z for v in f.verts) > z0 + skip)
    bm.free(); return a


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    P, bad = make_all(), []
    print("PARTS")
    for n, o in P.items():
        e, shells = ft.problems(o); m = down(n); lo, hi = size(o, m)
        print(f"  {n}: {hi[0]-lo[0]:.1f} x {hi[1]-lo[1]:.1f} on the bed, {hi[2]-lo[2]:.1f} tall, {ft.volume(o)/1000:.1f} cm3, "
              f"open edges {e}, pieces {shells}, overhang {hanging(o, m):.0f} mm2, {hanging(o, m, CORNER_R + .05):.0f} above the rounded edge")
        if e or shells != 1: bad.append(f"{n} is not one closed solid")
    board = ft.board_dummy(); other = extras()
    names = list(P)
    def test(label, a, b, tol=1e-2):
        v = ft.overlap(a, b)
        if v > tol: bad.append(f"{label}: {v:.2f} mm3")
    for i, n in enumerate(names):
        for k in names[i + 1:]: test(f"{n} / {k}", P[n], P[k])
        for k, o in {**board, **other}.items(): test(f"{n} / {k}", P[n], o)
    for k, o in other.items():
        for j, q in board.items(): test(f"{k} / {j}", o, q)
    print("ASSEMBLY")
    # The board slides in from the back with the brackets on it, before the speaker holder goes in.
    path = ft.plate(GLASS_W, GLASS_H, GLASS_R, GLASS_Y, BODY_D + 1); test("board sliding in / Body", path, P["Body"])
    for s in (-1, 1):
        x = s * HOLES_W / 2
        q = box(x - STRAP_W / 2, x + STRAP_W / 2, STRAP_Y, BODY_D + 1, GLASS_Z - POST_W - 2.7, GLASS_Z + POST_W + 2.7)
        test("bracket sliding in / Body", q, P["Body"])
    # The back hooks in at the top, then swings shut.
    piv = Vector((0, LIP_Y, BODY_H - WALL - LID_LIP[2]))
    for deg in (0, .5, 1, 2, 4, 7, 10):
        best = min(ft.overlap(c, P["Body"]) for c in
                   [turn(P["Back"], Matrix.Translation((0, dy, -dz)) @ Matrix.Translation(piv) @ Matrix.Rotation(math.radians(deg), 4, "X") @ Matrix.Translation(-piv))
                    for dy in (0, .2, .5, 1) for dz in ((0, .05) if deg < 4 else (0, .3, .6, .9))])
        print(f"  back open {deg} degrees: overlap {best:.2f} mm3")
        if best > .05: bad.append(f"back does not swing at {deg} degrees")
    pull = ft.overlap(turn(P["Back"], Matrix.Translation((0, 1.0, 0))), P["Body"])
    print(f"  back pulled 1 mm straight out: the clip catches with {pull:.1f} mm3")
    if pull < .5: bad.append("clip does not hold")

    print("BALANCE (board weight is a guess)")
    m = my = 0
    for n, o in P.items():
        if n == "Back bar": continue
        bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.triangulate(bm, faces=bm.faces); vol = c = 0
        for f in bm.faces:
            a, b, d = (v.co for v in f.verts); t = a.dot(b.cross(d)) / 6; vol += t; c += t * (a.y + b.y + d.y) / 4
        bm.free(); g = abs(vol) / 1000 * 1.24 * (.4 if ("arm" in n or "foot" in n) else 1); m += g; my += g * c / vol
    foot = [v.co.y for v in P["Left foot"].data.vertices if v.co.z < size(P["Left foot"])[0][2] + .02]
    low = -size(P["Left foot"])[0][2]
    for bw in (50, 80, 110):
        cy = (my + bw * 8) / (m + bw); W = (m + bw) / 1000 * 9.81; h = GLASS_Z + low
        print(f"  board {bw} g: total {m+bw:.0f} g, weight sits {cy - min(foot):.1f} mm behind the front of the feet; "
              f"a press on mid-screen tips it at {W * (max(foot) - cy) / h:.1f} N, or {W * (BACK_BAR[2] + BACK_BAR[1] / 2 - cy) / h:.1f} N with the back bar")
    def place(ns, spots):
        items = []
        for n, (x, y) in zip(ns, spots):
            o, t = P[n], down(n); lo, hi = size(o, t)
            items.append((o, Matrix.Translation((-lo[0], -lo[1], -lo[2])) @ t, [(x, y)]))
            if x + hi[0] - lo[0] > 246 or y + hi[1] - lo[1] > 246: bad.append(f"{n} is off the bed")
        return items
    ft.write_3mf(HERE / "case.3mf", place([n for n in names if n not in RED],
                 [(20, 20), (130, 20), (20, 145), (32, 145), (50, 145), (90, 145), (140, 145), (180, 145)]))
    ft.write_3mf(HERE / "feet.3mf", place(RED, [(80, 100), (140, 100)]))
    print("PROBLEMS:" if bad else "All checks clear.")
    for b in bad: print("  " + b)
    return not bad


if __name__ == "__main__":
    if not main():
        sys.exit(1)
