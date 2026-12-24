"""Checks the v2 layout for overlaps and draws layout.svg. Not a printable case.

Run:  python3 v2/case/layout.py
Parts are boxes. Arms and feet come from v1/case/kirby.3mf, scaled.
"""
import itertools, re, sys, zipfile
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from params import *

HERE = Path(__file__).parent
V1 = HERE.parents[1] / "v1/case/kirby.3mf"


def v1_limbs():
    """Arms and feet from v1, moved to v2's axes and scaled. Depth is scaled about each part's own middle."""
    t = zipfile.ZipFile(V1).read("3D/Objects/Kirby.stl_20.model").decode()
    v = [tuple(map(float, m)) for m in re.findall(r'<vertex x="([^"]+)" y="([^"]+)" z="([^"]+)"', t)]
    f = [tuple(map(int, m)) for m in re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"', t)]
    par = list(range(len(v)))
    def find(a):
        while par[a] != a:
            par[a] = par[par[a]]; a = par[a]
        return a
    for a, b, c in f:
        par[find(a)] = find(b); par[find(b)] = find(c)
    groups = {}
    for i in range(len(v)):
        groups.setdefault(find(i), []).append(i)
    out = {}
    for ids in groups.values():
        p = [v[i] for i in ids]
        lo = [min(q[k] for q in p) for k in range(3)]; hi = [max(q[k] for q in p) for k in range(3)]
        if lo[0] < -39 and hi[0] > 39:
            continue                                             # the body itself
        name = ("left " if hi[0] < 0 else "right ") + ("arm" if lo[2] > 0 else "foot")
        ym = (lo[1] + hi[1]) / 2; s = (SX + SZ) / 2
        mid = BODY_D / 2 + (FEET_SHIFT if "foot" in name else 0)
        out[name] = [(x * SX, ym + mid + (y - ym) * s, (z + 41.047) * SZ) for x, y, z in p]
    assert len(out) == 4, out.keys()
    return out


def bounds(p):
    return tuple(g(q[k] for q in p) for k in range(3) for g in (min, max))


def on_board(u0, u1, w0, w1, d0, d1):
    return (u0, u1, GLASS_Y + d0, GLASS_Y + d1, GLASS_Z + w0, GLASS_Z + w1)


def parts():
    """name -> (group, box). Boxes in the same group belong to one object and may touch."""
    P = {}
    gw, gh = GLASS_W / 2, GLASS_H / 2
    P["glass"] = ("board", on_board(-gw, gw, -gh, gh, 0, GLASS_T))
    P["LCD + ribbon"] = ("board", on_board(*LCD, GLASS_T, LCD_BACK))
    P["PCB"] = ("board", on_board(*PCB, LCD_BACK, PCB_BACK))
    P["back parts"] = ("board", on_board(*PCB, PCB_BACK, BOARD_D))
    P["header plugs"] = ("board", on_board(*HEADER, BOARD_D, BOARD_D + HEADER_PLUG))
    for s, n in ((-1, "left"), (1, "right")):
        x = s * HOLES_W / 2
        P[f"{n} bracket"] = ("bracket", (x - STRAP_W / 2, x + STRAP_W / 2, STRAP_Y, STRAP_Y + STRAP_T,
                                         GLASS_Z - POST_W - 2.7, GLASS_Z + POST_W + 2.7))
        for t, m in ((-1, "lower"), (1, "upper")):
            z = GLASS_Z + t * POST_W
            P[f"{m} {n} post"] = ("bracket", (x - POST_R, x + POST_R, WALL, STRAP_Y, z - POST_R, z + POST_R))
    y, z = GLASS_Y + USB_DEPTH, GLASS_Z + USB_W
    P["USB plug"] = ("cable", (USB_MOUTH_U - PLUG_L, USB_MOUTH_U, y - PLUG_H / 2, y + PLUG_H / 2,
                               z - PLUG_W / 2, z + PLUG_W / 2))
    P["USB cable"] = ("cable", (USB_MOUTH_U - PLUG_L - 20, USB_MOUTH_U - PLUG_L, y - 2.5, y + 2.5, z - 2.5, z + 2.5))
    l, h, t = SPK_MAX
    P["speaker space"] = ("speaker", (IN_X - t, IN_X, SPK_Y - l / 2, SPK_Y + l / 2, SPK_Z - h / 2, SPK_Z + h / 2))
    w, d, t = SENSOR
    top = BODY_H - WALL
    P["light sensor"] = ("sensor", (-w / 2, w / 2, SENSOR_Y - d / 2, SENSOR_Y + d / 2, top - t, top))
    P["sensor plug"] = ("sensor", (-4, 4, SENSOR_Y - d / 2 - 10, SENSOR_Y - d / 2, top - t, top))
    w, d, t = CLOCK_CELL
    P["clock battery space"] = ("cell", (-w / 2, w / 2, 30, 30 + d, WALL, WALL + t))
    for n in ("RESET", "BOOT"):
        r = 1.25; yb = GLASS_Y + BUTTON_DEPTH
        P[f"{n} tool path"] = ("tool", (BUTTON_U[n] - r, BUTTON_U[n] + r, yb - r, yb + r, -20, GLASS_Z + BUTTON_TIP_W - 1.1))
    L, T, G = LID_LIP
    o, i = IN_X - G, IN_X - G - T
    zb, zt = WALL + G, BODY_H - WALL - G
    P["lid lip left"] = ("lid", (-o, -i, BODY_D - L, BODY_D, zb, zt))
    P["lid lip right"] = ("lid", (i, o, BODY_D - L, BODY_D, zb, zt))
    P["lid lip bottom"] = ("lid", (-o, o, BODY_D - L, BODY_D, zb, zb + T))
    P["lid lip top"] = ("lid", (-o, o, BODY_D - L, BODY_D, zt - T, zt))
    return P


def gap(a, b):
    """Distance along the axis that separates two boxes most. Negative means they overlap."""
    return max(max(a[2 * k] - b[2 * k + 1], b[2 * k] - a[2 * k + 1]) for k in range(3))


def check(P, limbs):
    bad, tight = [], []
    everything = dict(P)
    for n, p in limbs.items():       # feet sit under and beside the body, so give each part its own box
        for where, q in (("under", [c for c in p if c[2] <= 0.01]), ("beside", [c for c in p if c[2] > 0.01])):
            if q:
                everything[f"{n} {where}"] = ("limbs", bounds(q))
    for (n, (g, a)), (m, (h, b)) in itertools.combinations(everything.items(), 2):
        if g == h:
            continue
        d = gap(a, b)
        (bad if d < -1e-6 else tight).append((d, n, m))
    inside = (-IN_X, IN_X, WALL, BODY_D + LID_T / 2, WALL, BODY_H - WALL)
    for n, (g, a) in P.items():
        if g in ("cable", "tool"):
            continue
        d = min(s * (a[k] - inside[k]) for k, s in enumerate((1, -1) * 3))
        if d < -1e-6:
            bad.append((d, n, "case wall"))
        else:
            tight.append((d, n, "case wall"))
    # things that pass through or sit on a wall
    p = P["USB plug"][1]
    sy, sz = GLASS_Y + USB_DEPTH, GLASS_Z + USB_W
    tests = {"plug to edge of USB opening": min(USB_SLOT_H / 2 - PLUG_H / 2, USB_SLOT_W / 2 - PLUG_W / 2)}
    def wall_gap(limb, y, z, ry, rz):
        b = bounds(limbs[limb]); return max(b[2] - y - ry, y - ry - b[3], b[4] - z - rz, z - rz - b[5])
    for s in ("arm", "foot"):
        tests[f"left {s} to USB opening"] = wall_gap(f"left {s}", sy, sz, USB_SLOT_H / 2, USB_SLOT_W / 2)
        tests[f"right {s} to speaker space"] = wall_gap(f"right {s}", SPK_Y, SPK_Z, SPK_MAX[0] / 2, SPK_MAX[1] / 2)
    b = bounds(limbs["left foot"])
    tests["left foot to RESET hole"] = BUTTON_U["RESET"] - BUTTON_HOLE / 2 - b[1]
    a = on_board(*ANTENNA, PCB_BACK, BOARD_D); s = P["speaker space"][1]
    tests["speaker space to antenna"] = gap(a, s)
    for n, d in tests.items():
        (bad if d < 0 else tight).append((d, n, ""))
    return bad, sorted(tight), tests


COL = {"board": "#3b6ea8", "bracket": "#7a7a7a", "cable": "#222222", "speaker": "#d08a1d", "sensor": "#2f8f5b",
       "cell": "#8b5fbf", "tool": "#c0392b", "lid": "#b98a96", "limbs": "#f3b6c3"}


def hull(pts):
    pts = sorted(set(pts))
    def half(ps):
        h = []
        for p in ps:
            while len(h) > 1 and (h[-1][0]-h[-2][0])*(p[1]-h[-2][1]) - (h[-1][1]-h[-2][1])*(p[0]-h[-2][0]) <= 0:
                h.pop()
            h.append(p)
        return h[:-1]
    return half(pts) + half(pts[::-1])


def draw(P, limbs, path):
    s = 3.4
    o = []
    text = lambda x, y, t, size=12, anchor="start", col="#222", extra="": o.append(
        f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" fill="{col}" {extra}>{t}</text>')
    # view: name, origin, functions from (x, y, z) to page mm, labels
    views = {
        "Front (looking at the face)": ((330, 420), lambda x, y, z: (x, -z)),
        "Right side, looking through the wall": ((660, 420), lambda x, y, z: (y, -z)),
        "Top, looking down": ((330, 850), lambda x, y, z: (x, -y)),
    }
    for title, ((ox, oy), fn) in views.items():
        pt = lambda x, y, z: (ox + fn(x, y, z)[0] * s, oy + fn(x, y, z)[1] * s)
        def rect(b, **kw):
            c = [pt(b[i], b[2 + j], b[4 + k]) for i in (0, 1) for j in (0, 1) for k in (0, 1)]
            x0, x1 = min(q[0] for q in c), max(q[0] for q in c); y0, y1 = min(q[1] for q in c), max(q[1] for q in c)
            a = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in kw.items())
            o.append(f'<rect x="{x0:.1f}" y="{y0:.1f}" width="{x1-x0:.1f}" height="{y1-y0:.1f}" {a}/>')
            return x0, y0, x1, y1
        for n, p in limbs.items():
            o.append('<polygon points="' + " ".join(f"{x:.1f},{y:.1f}" for x, y in hull([tuple(round(c, 1) for c in pt(*q)) for q in p]))
                     + '" fill="#f7cdd6" stroke="#c98a99"/>')
        body = (-BODY_W / 2, BODY_W / 2, 0, BODY_D, 0, BODY_H)
        x0, y0, x1, y1 = rect(body, fill="#fdeef1", stroke="#b0607a", stroke_width=1.6, rx=8)
        front = title.startswith("Front"); side = title.startswith("Right")
        if not front:
            rect((-BODY_W / 2, BODY_W / 2, BODY_D, BODY_D + LID_T, 0, BODY_H), fill="#f7cdd6", stroke="#b0607a")
        rect((-IN_X, IN_X, WALL, BODY_D, WALL, BODY_H - WALL), fill="none", stroke="#d9a3b1", stroke_dasharray="4 3")
        for n, (g, b) in P.items():
            if g == "lid":
                rect(b, fill=COL[g], fill_opacity=.35, stroke="none"); continue
            rect(b, fill=COL[g], fill_opacity=.22, stroke=COL[g], stroke_width=1)
        rs = (IN_X - SPK_T, IN_X, SPK_Y - SPK_L / 2, SPK_Y + SPK_L / 2, SPK_Z - SPK_H / 2, SPK_Z + SPK_H / 2)
        rect(rs, fill=COL["speaker"], fill_opacity=.6, stroke=COL["speaker"])
        text((x0 + x1) / 2, y0 - (24 if front else 24), title, 15, "middle", extra='font-weight="600"')
        if front:
            rect((-OPEN_W / 2, OPEN_W / 2, 0, 1, GLASS_Z - OPEN_H / 2, GLASS_Z + OPEN_H / 2), fill="#111", fill_opacity=.78, stroke="none", rx=5)
            a, b = pt(0, 0, GLASS_Z)
            text(a, b, f"screen opening {OPEN_W:.1f} × {OPEN_H:.1f}", 13, "middle", "#fff")
            text(a, b + 17, f"glass behind it {GLASS_W} × {GLASS_H:.0f}", 12, "middle", "#ccc")
            top = GLASS_Z + OPEN_H / 2
            a, b = pt(0, 0, (top + BODY_H) / 2)
            text(a, b + 4, f"clear for your eyes: {BODY_H - top:.1f} high", 13, "middle", "#a2455f")
            text(*pt(-86, 0, GLASS_Z + 8), "USB-C", 12)
            a, b = pt((BUTTON_U["RESET"] + BUTTON_U["BOOT"]) / 2, 0, -13)
            text(a, b + 40, "RESET (left) and BOOT (right)", 11, "middle", COL["tool"])
            text(a, b + 54, "paper-clip holes in the underside", 11, "middle", COL["tool"])
            a, b = pt(12, 0, 102); text(a, b, "sensor", 11, "start", COL["sensor"])
            a, b = pt(51, 0, SPK_Z); text(a, b, "speaker", 12, "start", COL["speaker"])
        elif side:
            a, b = pt(0, SPK_Y, SPK_Z)
            text(a, b + 66, "space for up to 30 × 30", 11, "middle", COL["speaker"])
            text(a, b + 32, "speaker", 11, "middle", COL["speaker"])
            a, b = pt(0, SENSOR_Y, 98); text(a, b, "light sensor", 11, "middle", COL["sensor"])
            a, b = pt(0, STRAP_Y, 88); text(a - 40, b - 12, "board", 11, "start", COL["board"])
            a, b = pt(0, 32, 64); text(a, b, "jumper plugs", 11, "start", COL["board"])
            a, b = pt(0, 40, 12); text(a, b, "clock battery", 11, "middle", COL["cell"])
            a, b = pt(0, BODY_D + LID_T + 3, 55); text(a, b, "lid", 11)
            a, b = pt(0, (BODY_D + LID_T) / 2, 0)
            text(a, b + 54, f"{BODY_D:.0f} body + {LID_T:.0f} lid", 12, "middle")
        else:
            text(*pt(-86, 17, 0), "USB-C", 12)
            a, b = pt(11, SENSOR_Y + 8, 0); text(a, b, "light sensor", 11, "start", COL["sensor"])
            a, b = pt(0, 20, 0); text(a, b, "jumper plugs", 11, "middle", COL["board"])
            a, b = pt(35, SPK_Y, 0); text(a, b, "speaker", 11, "end", COL["speaker"])
            a, b = pt(0, 0, 0); text(a, b + 18, "front", 12, "middle")
    b = bounds([q for p in limbs.values() for q in p])
    x, y = 590, 640
    for i, t in enumerate([
        "v2 layout, sizes in mm",
        f"Body {BODY_W:.0f} × {BODY_H:.0f}, {BODY_D + LID_T:.0f} deep with the lid",
        f"With arms and feet: {b[1]-b[0]:.0f} wide, {BODY_H - b[4]:.0f} tall",
        "Pink limbs: your v1 arms and feet, scaled",
        "Pale boxes: space kept free, not real part shapes",
        "Speaker, USB plug and button positions are estimates",
    ]):
        text(x, y + i * 21, t, 15 if i == 0 else 13, extra='font-weight="600"' if i == 0 else "")
    path.write_text('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1010 890" font-family="Helvetica, Arial, sans-serif">'
                    '<rect width="1010" height="890" fill="#fff"/>' + "\n".join(o) + "</svg>\n")


if __name__ == "__main__":
    limbs, P = v1_limbs(), parts()
    bad, tight, tests = check(P, limbs)
    print("OVERLAPS:" if bad else "No overlaps.")
    for d, n, m in bad:
        print(f"  {n} / {m}: {-d:.2f} mm")
    print("Tightest gaps:")
    for d, n, m in [t for t in tight if t[0] > 1e-6][:12]:
        print(f"  {d:5.2f}  {n} / {m}")
    print("Openings and walls:")
    for n, d in tests.items():
        print(f"  {d:5.2f}  {n}")
    for n, p in limbs.items():
        print(f"  {n}: " + " ".join(f"{c:.1f}" for c in bounds(p)))
    draw(P, limbs, HERE / "layout.svg")
    sys.exit(bool(bad))
