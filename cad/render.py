"""Pictures of the finished bands and exploded views. Run: python cad/render.py [name ...] [--quick]
Needs build123d, numpy, pillow, matplotlib and g++. For the Air run case/air/shell.py first."""
import os, subprocess, struct, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); CASE = os.path.join(HERE, "..", "case"); sys.path[:0] = [CASE, HERE]
import numpy as np
from build123d import *
TMP = tempfile.mkdtemp(); EXE = os.path.join(TMP, "trace"); QUICK = "--quick" in sys.argv; WANT = [a for a in sys.argv[1:] if a[0] != "-"]
if __name__ == "__main__": subprocess.run(["g++", "-O3", "-march=native", "-ffast-math", "-fopenmp", os.path.join(HERE, "trace.cpp"), "-o", EXE], check=True)
lin = lambda h: tuple((int(h[i:i + 2], 16) / 255) ** 2.2 for i in (1, 3, 5))
def mat(hexcol, rough=.5, metal=0, kind=0, emit=0, spec=.04): return (*lin(hexcol), rough, metal, kind, emit, spec)
STEEL, COPPER = mat("#d9dbde", .22, 1), mat("#d8a26a", .25, 1); PLATE = mat("#c4c7cb", .5, 1); CLEAR = mat("#cfd6da", .05, 0, 1); BLACK = mat("#151617", .35)
GREEN, CHIP, SILVER, GOLD = mat("#0f5a33", .45), mat("#1b1c1f", .4), mat("#c6c9cd", .3, 1), mat("#d9b45a", .3, 1)

def soften(t, deg=58):
    """round off the shading between neighbouring faces that meet at less than deg (the Air skin is lofted in narrow bands)"""
    t = t.copy(); P = t[:, :9].reshape(-1, 3); Nn = t[:, 9:18].reshape(-1, 3); _, inv = np.unique(np.round(P, 3), axis=0, return_inverse=True); inv = inv.reshape(-1); o = np.argsort(inv, kind="stable"); cut = np.flatnonzero(np.diff(inv[o])) + 1; c = np.cos(np.radians(deg)); new = Nn.copy()
    for g in np.split(o, cut):
        n = Nn[g]; q = (n @ n.T > c) @ n; new[g] = q / (np.linalg.norm(q, axis=1)[:, None] + 1e-20)
    t[:, 9:18] = new.reshape(-1, 9); return t

def mesh(shape, tol=.02, ang=.12):
    """triangles with smooth normals inside each CAD face"""
    out = []
    for f in shape.faces():
        v, t = f.tessellate(tol, ang)
        if not t: continue
        v = np.array([(p.X, p.Y, p.Z) for p in v]); t = np.array(t); g = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); n = np.zeros_like(v)
        for k in range(3): np.add.at(n, t[:, k], g)
        n /= np.linalg.norm(n, axis=1)[:, None] + 1e-20
        if f.geom_type == GeomType.PLANE: q = f.normal_at(); n[:] = (q.X, q.Y, q.Z)      # thin triangles would give false creases
        out.append(np.concatenate([v[t].reshape(-1, 9), n[t].reshape(-1, 9), np.zeros((len(t), 6))], 1))
    return np.concatenate(out)

def move(t, R=np.eye(3), d=(0, 0, 0)):
    t = t.copy()
    for k in range(3): t[:, 3 * k:3 * k + 3] = t[:, 3 * k:3 * k + 3] @ R.T + d; t[:, 9 + 3 * k:12 + 3 * k] = t[:, 9 + 3 * k:12 + 3 * k] @ R.T
    return t

def shoot(name, items, eye, at, fov, w, h, bg, spp, ground=None, up=(0, 0, 1), ortho=0, expo=1.0, fade=None):
    """items: [(triangles, material)]; returns the picture. fade: two colours for a soft gradient behind a floating object"""
    from PIL import Image
    if QUICK: w, h, spp = w // 2, h // 2, 40
    mats = list(dict.fromkeys(m for _, m in items)); n = sum(len(t) for t, _ in items); scene, ppm = os.path.join(TMP, name + ".bin"), os.path.join(TMP, name + ".ppm")
    with open(scene, "wb") as f:
        f.write(struct.pack("8i9ff f3f f", n, len(mats), w, h, spp, ortho, ground is not None, 0, *eye, *at, *up, fov, ground or 0, *lin(bg), expo)); f.write(np.array(mats, "<f4").tobytes())
        for t, m in items:
            a = np.zeros(len(t), dtype=[("f", "<f4", 24), ("m", "<i4")]); a["f"] = t; a["m"] = mats.index(m); f.write(a.tobytes())
    print(name, subprocess.run([EXE, scene, ppm, ppm + ".a"], check=True, capture_output=True, text=True, env={**os.environ, "OMP_NUM_THREADS": "6"}).stdout.strip(), flush=True); img = Image.open(ppm).convert("RGB")
    if not fade: return img
    a = np.asarray(Image.open(ppm + ".a"), float)[..., None] / 255; hexv = lambda c: np.array([int(c[i:i + 2], 16) for i in (1, 3, 5)], float); H, W = a.shape[:2]; y, x = np.mgrid[0:H, 0:W]; k = np.clip((.35 * x / W + .65 * y / H), 0, 1)[..., None]; k = k * k * (3 - 2 * k)
    obj = np.asarray(img, float) - (1 - a) * hexv(bg); out = obj + (1 - a) * (hexv(fade[0]) * (1 - k) + hexv(fade[1]) * k); cut = np.concatenate([np.clip(np.where(a > 0, obj / np.maximum(a, 1e-3), 0), 0, 255), a * 255], 2)
    Image.fromarray(cut.astype(np.uint8), "RGBA").save(os.path.join(TMP, name + "-cut.png")); global CUT; CUT = Image.fromarray(cut.astype(np.uint8), "RGBA"); return Image.fromarray(np.clip(out + np.random.default_rng(1).uniform(-.5, .5, (H, W, 1)), 0, 255).astype(np.uint8))

LEDG = mat("#22e060", kind=3, emit=2.2); RESIN = mat("#dfe6e8", .08, 0, 1); EPOXY = mat("#1d1f22", .3)
PCOL = dict(ceramic=mat("#b08a5e", .5), black=mat("#1a1a1c", .45), coil=mat("#4a4c50", .5), chip=CHIP, sensor=mat("#2a2320", .15), led=LEDG, metal=GOLD, shield=SILVER)
def electronics(which):
    """all 85 fitted parts as (ref, triangles, material), from the checked web model"""
    import json
    d = os.path.join(HERE, "..", "docs", "models", which); J = json.load(open(d + ".json")); B = open(d + ".bin", "rb").read(); out = []
    for p in J["parts"]:
        if not p.get("side"): continue
        P = np.frombuffer(B, "<i2", p["v"] * 4, p["p"]).reshape(-1, 4)[:, :3] / J["scale"]; N = np.frombuffer(B, "i1", p["v"] * 4, p["nr"]).reshape(-1, 4)[:, :3] / 127; I = np.frombuffer(B, "<u4" if p["wide"] else "<u2", p["n"], p["i"])
        for a, n, m in p["groups"]: k = I[a:a + n]; out.append((p["id"], np.concatenate([P[k].reshape(-1, 9), N[k].reshape(-1, 9), np.zeros((n // 3, 6))], 1), PCOL["chip" if p["id"] == "LED1" else m]))
    assert len({o[0] for o in out}) == 85; return out

def standard():
    import standard as S
    body, dark = mat("#26282c", .42), mat("#1d1f22", .5)
    pod = [(mesh(S.shell), body), (mesh(S.cover), dark), (mesh(S.finger), STEEL), (mesh(S.win), CLEAR), (mesh(S.led), CLEAR), (mesh(S.inn["pcb"]), GREEN)]
    pod += [(mesh(m), COPPER if k == "temp slug" else STEEL) for k, m in S.metal.items()] + [(mesh(s), STEEL) for s in S.screws]
    pod += [(t, m) for _, t, m in electronics("standard")] + [(mesh(S.battery), mat("#aeb4ba", .35)), (mesh(S.inn["motor"]), SILVER), (mesh(S.ring), mat("#c2410c", .6))]
    return pod
def air(light=False):
    """same graphite as the standard band; light: the slightly paler shades of the exploded views"""
    sys.path.insert(0, os.path.join(CASE, "air")); import parts as A
    a = import_step(os.path.join(CASE, "air", "exports", "assembly.step")); body, dark = (mat("#33363b", .42), mat("#24262a", .5)) if light else (mat("#26282c", .42), mat("#1d1f22", .5)); out = []
    for c in a.children:
        l = c.label
        if l == "routed_board":
            for q in c.children:
                if "PCB" in q.label: out.append((mesh(q.moved(c.location), .05, .4), GREEN, l))
            continue
        m = body if l == "shell_top" else dark if l == "shell_bottom" else PLATE if l.startswith("contact") else STEEL if l.startswith("contact") or l in ("motor", "temp_slug") else mat("#aeb4ba", .35) if l.startswith("cell") else None
        if m: out.append((soften(mesh(c)) if l.startswith("shell") else mesh(c), m, l))
    import extras as X
    resin, epoxy = X.air_fills({c.label: c for c in a.children}); out += [(mesh(q), RESIN, "fill_top" if k == "status" else "fill") for k, q in resin.items()] + [(mesh(q), EPOXY, "glue") for q in epoxy.values()] + [(t, m, "board part") for _, t, m in electronics("air")]
    global AIR; AIR = [o if len(o) == 3 else (*o, "") for o in out]
    return [o[:2] for o in out], a
FLIP = np.diag([1., -1., -1.])

def label(img, name, title, sub, notes, proj):
    """callouts on an exploded view. notes: (3D point, side, text), top to bottom"""
    import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
    f = plt.figure(figsize=(16, 16 * img.height / img.width)); ax = f.add_axes([0, 0, 1, 1]); ax.imshow(img); ax.axis("off"); W, Hh = img.size
    ax.text(.03 * W, .045 * Hh, title, fontsize=22, weight="bold", color="#1c1e21"); ax.text(.03 * W, .07 * Hh, sub, fontsize=11, color="#555")
    for side in "LR":
        ns = [(proj(p), t) for p, s, t in notes if s == side]; ns.sort(key=lambda q: q[0][1]); y = -1e9
        ys = []
        for (px, py), t in ns: y = max(py, y + (.058 if t.count("\n") else .042) * Hh); ys.append(y)
        over = max(0, ys[-1] - .97 * Hh) if ys else 0
        for ((px, py), t), yy in zip(ns, ys):
            yy -= over; x = .27 * W if side == "L" else .74 * W
            ax.plot([px, x], [py, yy], color="#c2410c", lw=1.1); ax.plot(px, py, "o", ms=4.5, color="#c2410c"); ax.text(x + (-.008 if side == "L" else .008) * W, yy, t, ha="right" if side == "L" else "left", va="center", fontsize=12, color="#1c1e21", linespacing=1.25)
    f.savefig(os.path.join(HERE, name + ".png"), dpi=125); f.savefig(os.path.join(HERE, name + ".pdf"), dpi=200, metadata={"CreationDate": None}); plt.close(f)
def ortho(eye, at, up, size, w, h):
    n = np.array(eye, float) - at; n /= np.linalg.norm(n); x = np.cross(up, n); x /= np.linalg.norm(x); y = np.cross(n, x)
    return lambda p: ((np.array(p) - at) @ x / size * h + w / 2, h / 2 - (np.array(p) - at) @ y / size * h)
def save(img, name): img.save(os.path.join(HERE, name + ".png"), optimize=True)
want = lambda n: not WANT or n in WANT

if __name__ != "__main__": WANT = ["none"]
BLUSH, FOG = ("#fff1ec", "#f08a77"), ("#fbfbff", "#c9d0e6")
turn = lambda a: np.array([[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1.]]); lean = lambda a: np.array([[1, 0, 0], [0, np.cos(a), -np.sin(a)], [0, np.sin(a), np.cos(a)]])
def product(name, items, eye, at, fov, w, h, fade, spp=220): save(shoot(name, items, eye, at, fov, w, h, fade[1], spp, fade=fade), name); CUT.save(os.path.join(HERE, "..", "docs", "img", name + "-cut.webp"), quality=90)
over = lambda it: [(move(t, FLIP), m) for t, m in it]
if any(want(n) for n in ("standard-finished", "standard-finished-skin-side", "both-finished")):
    big = standard()
    if want("standard-finished"): product("standard-finished", big, (88, -120, 84), (0, 0, 5), 19, 1800, 1400, FOG)
    if want("standard-finished-skin-side"): product("standard-finished-skin-side", over(big), (62, -112, 104), (0, 0, -5), 19, 1800, 1400, FOG)
if any(want(n) for n in ("air-finished", "air-finished-skin-side", "air-side", "both-finished")):
    small, _ = air()
    if want("air-finished"): product("air-finished", small, (88, -120, 84), (0, 0, 4), 15, 1800, 1400, BLUSH)
    if want("air-finished-skin-side"): product("air-finished-skin-side", over(small), (62, -112, 104), (0, 0, -4), 15, 1800, 1400, BLUSH)
    if want("air-side"): product("air-side", small, (40, -170, 14), (0, 0, 4.2), 9.5, 1800, 760, BLUSH)
if want("both-finished"):
    it = [(move(t, turn(.2), (-25, 5, 0)), m) for t, m in big] + [(move(t, turn(-.12), (26, -5, 0)), m) for t, m in small]
    product("both-finished", it, (20, -190, 130), (0, 0, 5), 17.5, 2000, 1000, FOG)

# ---------------------------------------------------------------- exploded views with names
def lift(t, z): return move(t, d=(0, 0, z))
if want("standard-exploded"):
    import standard as S
    body, dark = mat("#33363b", .42), mat("#24262a", .5); Z = dict(finger=83, shell=60, bat=39, motor=23, board=8, ring=-9, cover=-22, win=-36, metal=-49, screw=-64)
    it = [(lift(mesh(S.finger), Z["finger"]), STEEL), (lift(mesh(S.shell), Z["shell"]), body), (lift(mesh(S.battery), Z["bat"]), mat("#aeb4ba", .35)), (lift(mesh(S.inn["motor"]), Z["motor"]), SILVER), (lift(mesh(S.inn["pcb"]), Z["board"]), GREEN),
          (lift(mesh(S.ring), Z["ring"]), mat("#c2410c", .6)), (lift(mesh(S.cover), Z["cover"]), dark), (lift(mesh(S.win), Z["win"]), mat("#8fc7e8", .1)), (lift(mesh(S.led), Z["win"]), mat("#5aa9d6", .1))]
    it += [(lift(t, Z["board"]), m) for _, t, m in electronics("standard")] + [(lift(mesh(m), Z["metal"]), COPPER if k == "temp slug" else STEEL) for k, m in S.metal.items()] + [(lift(mesh(s), Z["screw"]), STEEL) for s in S.screws]
    eye, at, size, w, h = (110, -190, 118), (0, 0, 15), 212, 1900, 2200
    img = shoot("standard-exploded", it, eye, at, size, w, h, "#f3f2ef", 200, None, ortho=1); w, h = img.size
    label(img, "standard-exploded", "Standard band: every layer", "Finger side at the top, skin side at the bottom. Computer model; nothing has been built yet.", [
        ((-8, 0, 11 + Z["finger"]), "R", "Finger contact, 316L steel (E2)"), ((14, -13, 7 + Z["shell"]), "R", "Top shell, printed,\nlugs for a 20 mm strap"), ((8, -10.2, 7 + Z["bat"]), "R", "Battery: LiPo 502030, 250 mAh"),
        ((-12.5, -4, 2.3 + Z["motor"]), "L", "Motor VC0825B002F, 8 x 2.5 mm"), ((8, -5, 4.2 + Z["board"]), "R", "U1 radio module YJ-18039:\nprocessor (nRF52840), Bluetooth"), ((-9.8, -8, 3.2 + Z["board"]), "L", "U7 memory W25Q128JW"),
        ((2, -11, 2 + Z["board"]), "L", "Circuit board with 85 parts; LEDs\nand light sensors are underneath"), ((14, -11.7, .8 + Z["ring"]), "R", "O-ring cord, 0.9 mm"), ((14, -13, .5 + Z["cover"]), "R", "Bottom cover, printed"), ((6, -5, .3 + Z["win"]), "R", "Two clear windows, printed"),
        ((-12.1, -6.8, .9 + Z["metal"]), "L", "2 skin contacts, 316L steel (E1, E3)"), ((0, 8, .6 + Z["metal"]), "R", "Temperature slug, copper"), ((9.5, -1.25, .9 + Z["metal"]), "R", "3 dock pins, steel:\n+5 V, GND, RESET"), ((-17.4, -10.4, 2 + Z["screw"]), "L", "2 screws, M1.4")], ortho(eye, at, (0, 0, 1), size, w, h))
if want("air-exploded"):
    peb, tree = air(True); Zk = lambda l: -32 if l in ("contact_E1", "contact_E3", "glue") else -22 if l == "fill" else 44 if l == "fill_top" else 52 if l[:7] == "contact" else -22 if l == "temp_slug" else -12 if l == "shell_bottom" else 36 if l == "shell_top" else 21 if l[:4] == "cell" else 11 if l == "motor" else 2
    it = [(lift(t, Zk(l)), m) for t, m, l in AIR]; eye, at, size, w, h = (90, -190, 112), (0, 0, 14), 138, 1900, 1900
    img = shoot("air-exploded", it, eye, at, size, w, h, "#f3f2ef", 200, None, ortho=1); w, h = img.size
    label(img, "air-exploded", "Air-size band: every layer", "Finger and charging side at the top, skin side at the bottom. On hold: no battery found yet. Nothing has been built.", [
        ((-6.1, -1.5, 8.2 + 52), "L", "E2 finger contact, 316L"), ((-1.9, 0, 8 + 52), "L", "RESET plate"), ((.35, -.6, 8.3 + 52), "R", "Charge plate, +5 V"), ((3.65, -.6, 8.2 + 52), "R", "Charge plate, GND"), ((-6.9, 5.3, 7.5 + 44), "L", "Clear window, status light"), ((10, -7.5, 5.5 + 36), "R", "Top shell, printed"),
        ((3, -5, 5 + 21), "R", "Battery space: 3 x 10 x 20 mm,\nprotection board included"), ((-11.3, -3, 3 + 11), "L", "Motor LCM0720A3134F, 7 mm"), ((1.8, -4.5, 3.3 + 2), "R", "U2 power chip nPM1300"), ((-4, -7, 2.4 + 2), "L", "Circuit board with 85 parts; U1 radio\nmodule, LEDs and sensors are underneath"),
        ((10, -7.5, 1.5 - 12), "R", "Bottom shell, printed"), ((-4.25, 0, .4 - 22), "L", "Temperature rod, 316L"), ((2.3, -3.3, .4 - 22), "R", "Clear resin, poured into\nthe three light openings"), ((-11, -2.7, .1 - 32), "L", "E1 skin contact, 316L"), ((-11.8, -4.6, .4 - 32), "L", "Epoxy, seals the wire slot"), ((5.4, -3.4, .1 - 32), "R", "E3 skin contact, 316L")], ortho(eye, at, (0, 0, 1), size, w, h))

# ---------------------------------------------------------------- charging: the contacts on the pod beside the spring pins in the dock
def sheet(name, title, sub, it, notes, size, at, w=2000, h=1300):
    """notes: (3D point, where the text starts as a share of the picture, text)"""
    import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
    eye = (at[0] + 60, at[1] - 150, at[2] + 150); img = shoot(name, it, eye, at, size, w, h, "#f3f2ef", 200, None, ortho=1); W, H = img.size; proj = ortho(eye, at, (0, 0, 1), size, W, H)
    f = plt.figure(figsize=(16, 16 * H / W)); ax = f.add_axes([0, 0, 1, 1]); ax.imshow(img); ax.axis("off"); ax.text(.03 * W, .05 * H, title, fontsize=22, weight="bold", color="#1c1e21"); ax.text(.03 * W, .083 * H, sub, fontsize=11, color="#555")
    for q, (fx, fy), t in notes: x, y = proj(q); ax.plot([x, fx * W], [y, fy * H], color="#c2410c", lw=1.3); ax.plot(x, y, "o", ms=5, color="#c2410c"); ax.text((fx + .005) * W, fy * H, t, va="center", fontsize=13, color="#1c1e21")
    f.savefig(os.path.join(HERE, name + ".png"), dpi=125); plt.close(f)
place = lambda t, d: move(t, d=d)
if want("standard-charging"):
    import extras as X, pod as SP
    K = X.std_dock(); D0, P0 = (30, 0, 20), (-36, 0, 11.1); dockm = mat("#9aa0aa", .5)
    it = [(place(t, P0), m) for t, m in over(standard())] + [(place(mesh(K["body"]), D0), dockm), (place(mesh(K["lid"]), D0), mat("#7d828c", .5)), (place(mesh(K["button"]), D0), BLACK), (place(mesh(K["cable"]), D0), BLACK)] + [(place(mesh(q), D0), GOLD) for q in K["pins"].values()]
    at3 = lambda q, z, o, f=1: (q[0] + o[0], f * q[1] + o[1], z + o[2]); C = {k.replace("dock ", "").replace("+5V", "+5 V"): v for k, v in SP.DOCK_PINS.items()}
    sheet("standard-charging", "Standard band: how it charges", "Left: the pod, skin side up. Right: the empty dock. The pod sits skin side down on three spring pins. Computer model; nothing has been built.", it,
        [(at3(C[k], 0, P0, -1), q, "Pod contact " + k) for k, q in (("+5 V", (.24, .78)), ("GND", (.27, .73)), ("RESET", (.30, .68)))] + [(at3(C[k], 1.3, D0), q, "Spring pin " + k) for k, q in (("RESET", (.74, .13)), ("GND", (.77, .17)), ("+5 V", (.80, .21)))] + [((D0[0] - 13, -17.5, 7.5), (.50, .90), "Button: hold 12 s to restart the band"), ((D0[0] - 3, -13.5, D0[2] + 13), (.56, .17), "Clip, front and back"), ((P0[0] - 12.1, -6.8, 11.1), (.04, .68), "Skin contact (ECG), not for charging")], 92, (-1, 0, 6))
if want("air-charging"):
    import extras as X
    d, pins = X.air_dock(); D0, P0 = (22, 0, 15.3), (-22, 0, 0); small, _ = air()
    it = [(place(t, P0), m) for t, m in small] + [(place(move(mesh(d), FLIP), D0), mat("#8f97a6", .5))] + [(place(move(mesh(q), FLIP), D0), GOLD) for q in pins.values()]
    sheet("air-charging", "Air: how it charges", "Left: the pod, finger side up. Right: the empty dock. The pod goes in finger side down, onto three spring pins. The dock's cable and button are not drawn.", it,
        [((X.AIR_POGO[k][0] + P0[0], 0, 7.9 if k == "RESET" else 8.25), q, "Charge plate " + k if k != "RESET" else "Reset plate") for k, q in (("RESET", (.20, .78)), ("+5 V", (.24, .73)), ("GND", (.28, .68)))] + [((X.AIR_POGO[k][0] + D0[0], 0, 15.3 - 7.5), q, "Spring pin " + k) for k, q in (("RESET", (.68, .14)), ("+5 V", (.72, .18)), ("GND", (.76, .22)))] + [((P0[0] - 6.1, 0, 8.25), (.015, .62), "Finger contact (ECG)"), ((D0[0] + 17.4, 0, 13), (.76, .91), "Rib: the pod fits only one way round")], 62, (0, 0, 5))
