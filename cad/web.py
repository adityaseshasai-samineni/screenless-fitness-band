"""3D models for the web page in docs/: every part with its name, place and job, straight from the CAD and the placement files.
Run case/air/shell.py first, then: python cad/web.py [air|standard]"""
import json, os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); OUT = os.path.join(ROOT, "docs", "models"); sys.path[:0] = [HERE, os.path.join(ROOT, "case")]
import numpy as np
from build123d import *
import boards, render
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection, PolyCollection

class Model:
    """parts packed as: positions int16 (1/1000 mm x scale), normals int8, indices uint16/uint32, in one file"""
    def __init__(s): s.bin = bytearray(); s.parts = []
    def put(s, a):
        while len(s.bin) % 4: s.bin.append(0)
        o = len(s.bin); s.bin += a.tobytes(); return o
    def add(s, tris, **meta):
        """tris: list of (n x 9 positions, n x 9 normals, n x 6 uv or None, material)"""
        groups, P, N, U, start = [], [], [], [], 0
        for p, n, u, m in tris: P.append(p.reshape(-1, 3)); N.append(n.reshape(-1, 3)); U.append(np.zeros((len(p) * 3, 2)) if u is None else u.reshape(-1, 2)); groups.append([start, len(p) * 3, m]); start += len(p) * 3
        P, N, U = np.concatenate(P), np.concatenate(N), np.concatenate(U); uv = any(t[2] is not None for t in tris)
        q = 500.0; row = np.concatenate([np.round(P * q), np.round(N * 127), np.round(U * 200)], 1).astype(np.int32); uni, inv = np.unique(row, axis=0, return_inverse=True); inv = inv.reshape(-1)
        assert np.abs(uni[:, :3]).max() < 32767; idx = inv.astype(np.uint16 if len(uni) < 65536 else np.uint32); lo, hi = P.min(0), P.max(0)
        d = dict(meta, v=len(uni), n=len(idx), wide=idx.dtype == np.uint32, p=s.put(np.c_[uni[:, :3], np.zeros(len(uni), int)].astype(np.int16)), nr=s.put(np.c_[uni[:, 3:6], np.zeros(len(uni), int)].astype(np.int8)), i=s.put(idx), groups=groups, lo=[round(float(x), 2) for x in lo], hi=[round(float(x), 2) for x in hi])
        if uv: d["uv"] = s.put(uni[:, 6:8].astype(np.int16))
        s.parts.append(d)
    def save(s, name, **head):
        os.makedirs(OUT, exist_ok=True); open(os.path.join(OUT, name + ".bin"), "wb").write(s.bin); json.dump(dict(head, scale=500, parts=s.parts), open(os.path.join(OUT, name + ".json"), "w"), separators=(",", ":"))
        print(name, len(s.parts), "parts,", sum(p["n"] for p in s.parts) // 3, "triangles,", len(s.bin) // 1024, "kB")

def tri(shape, mat, tol=.03, ang=.22):
    ps, ns = [], []
    for f in shape.faces():
        v, t = f.tessellate(tol, ang)
        if not t: continue
        v = np.array([(p.X, p.Y, p.Z) for p in v]); t = np.array(t); g = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); n = np.zeros_like(v)
        for k in range(3): np.add.at(n, t[:, k], g)
        n /= np.linalg.norm(n, axis=1)[:, None] + 1e-20
        if f.geom_type == GeomType.PLANE: q = f.normal_at(); n[:] = (q.X, q.Y, q.Z)      # thin triangles would give false creases
        ps.append(v[t].reshape(-1, 9)); ns.append(n[t].reshape(-1, 9))
    ps, ns = np.concatenate(ps), np.concatenate(ns)
    if mat.startswith("shell"):
        ns = render.soften(np.concatenate([ps, ns], 1))[:, 9:18]
    return ps, ns, None, mat
def bx(b): return Pos((b[0] + b[1]) / 2, (b[2] + b[3]) / 2, (b[4] + b[5]) / 2) * Box(b[1] - b[0], b[3] - b[2], b[5] - b[4])

BODYMAT = {"C": "ceramic", "R": "black", "L": "coil", "U": "chip", "D": "chip", "Q": "chip", "TVS": "chip", "PD": "sensor", "LED": "status"}
def electronics(m, which, step, boxes, zmid):
    """every fitted part of the board: KiCad's 3D model where there is one, else its body as a box. boxes: ref -> x0,x1,y0,y1,z0,z1"""
    pos, bom = boards.load(boards.BOARDS[which]); models = []
    for c in step.children:
        if c.label.endswith("PCB"): continue
        q = c.moved(step.location); b = q.bounding_box(); models.append((q, b.center(), b))
    used, nm, off = set(), 0, 0
    for ref in sorted(bom, key=boards.key):
        r = pos[ref]; x, y = float(r["PosX"]) - 130, float(r["PosY"]) + 100; side = "skin" if r["Side"] == "bottom" else "battery"; kind = boards.key(ref)[0]; bb = boxes[ref]
        cx, cy = (bb[0] + bb[1]) / 2, (bb[2] + bb[3]) / 2
        best = min(((np.hypot(c.X - cx, c.Y - cy), i) for i, (q, c, b) in enumerate(models) if i not in used and (c.Z < zmid) == (side == "skin")), default=(9, 0)); mat = "led" if which and ref in ("D1", "D2") else "shield" if ref == "U1" else BODYMAT[kind]
        if best[0] < .25 and ref != "U1":
            used.add(best[1]); s = models[best[1]][0]; so = sorted(s.solids(), key=lambda q: -q.volume); t = [tri(so[0], mat, .04, .4)] + [tri(q, "metal", .04, .4) for q in so[1:]]; nm += 1; off = max(off, best[0])
        else: t = [tri(bx(bb), mat)]
        val = bom[ref].get("Comment") or bom[ref].get("Value") or r["Val"]; part = next((bom[ref][k] for k in ("MPN", "Manufacturer Part", "Part") if bom[ref].get(k)), "")
        what = boards.job(which, ref) if ref in boards.JOB else {"C": "Capacitor", "R": "Resistor", "TVS": "Static protection", "L": "Coil"}[kind]
        m.add(t, id=ref, name=what, spec=" ".join(dict.fromkeys(q for q in (part, val) if q)), pkg=r["Package"].split("_")[0] + ("_" + r["Package"].split("_")[1] if "_" in r["Package"] else ""), layer="parts-" + side, side=side, at=[round(x, 2), round(y, 2)])
    print(which, len(bom), "board parts,", nm, "with KiCad 3D models, largest centre difference", round(float(off), 3), "mm"); assert len(bom) == 85

def artwork(which, x0, x1, y0, y1):
    """picture of both board faces from the copper in the KiCad file, seen from above in case coordinates"""
    txt = open(os.path.join(ROOT, which, boards.BOARDS[which]["pcb"])).read(); xy = lambda s: [(float(a) - 130, 100 - float(b)) for a, b in re.findall(r"\(xy ([-\d.]+) ([-\d.]+)\)", s)]
    tr = {"F": [], "B": []}; vias = []; pads = {"F": [], "B": []}; pour = {"F": [], "B": []}
    for s in boards.blocks(txt, "segment"):
        l = re.search(r'\(layer "(F|B)\.Cu"\)', s)
        if l: a, b = boards.pt(s, "start"), boards.pt(s, "end"); tr[l[1]].append(([(a[0] - 130, a[1] + 100), (b[0] - 130, b[1] + 100)], float(re.search(r"\(width ([\d.]+)", s)[1])))
    for s in boards.blocks(txt, "via"): a = boards.pt(s, "at"); vias.append((a[0] - 130, a[1] + 100, float(re.search(r"\(size ([\d.]+)", s)[1])))
    for s in boards.blocks(txt, "zone"):
        for f in boards.blocks("\n" + s.replace("\n\t\t(", "\n\t("), "filled_polygon"):
            l = re.search(r'\(layer "(F|B)\.Cu"\)', f)
            if l: pour[l[1]].append(xy(f))
    for s in boards.blocks(txt, "footprint"):
        q = re.search(r"\n\t\t\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)", s); fx, fy, fr = float(q[1]) - 130, 100 - float(q[2]), np.radians(float(q[3] or 0))
        for p in re.finditer(r'\(pad "[^"]*" (\w+) (\w+)\s*\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)\s*\(size ([-\d.]+) ([-\d.]+)\)(.{0,400}?)\(layers ([^)]*)\)', s, re.S):
            px, py, a, w, h = float(p[3]), -float(p[4]), np.radians(float(p[5] or 0)), float(p[6]), float(p[7]); c = (fx + px * np.cos(fr) - py * np.sin(fr), fy + px * np.sin(fr) + py * np.cos(fr))
            if p[2] == "circle": poly = [(c[0] + w / 2 * np.cos(t), c[1] + w / 2 * np.sin(t)) for t in np.linspace(0, 6.283, 28)]
            else: poly = [(c[0] + u * np.cos(a) - v * np.sin(a), c[1] + u * np.sin(a) + v * np.cos(a)) for u, v in ((-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2))]
            for l in "FB":
                if f'"{l}.Cu"' in p[9] or '"*.Cu"' in p[9]: pads[l].append(poly)
    for l, name in (("F", "battery"), ("B", "skin")):
        W = 2048; f = plt.figure(figsize=((x1 - x0) / 4, (y1 - y0) / 4), facecolor="#0b4a31"); ax = f.add_axes([0, 0, 1, 1]); ax.set_xlim(x0, x1); ax.set_ylim(y0, y1); ax.axis("off"); k = 72 / 4
        ax.add_collection(PolyCollection(pour[l], fc="#12603f", ec="none")); ax.add_collection(LineCollection([t[0] for t in tr[l]], linewidths=[t[1] * k for t in tr[l]], colors="#1d7a50", capstyle="round"))
        for x, y, d in vias: ax.add_patch(plt.Circle((x, y), d / 2, fc="#2a8a5c", ec="none")); ax.add_patch(plt.Circle((x, y), d / 4, fc="#083a26", ec="none"))
        ax.add_collection(PolyCollection(pads[l], fc="#e3bd62", ec="none")); f.savefig(os.path.join(OUT, f"{which}-{name}.jpg"), dpi=W / ((x1 - x0) / 4), pil_kwargs=dict(quality=86)); plt.close(f)
    print(which, "artwork:", {l: (len(tr[l]), len(pads[l]), len(pour[l])) for l in "FB"}, len(vias), "vias")

def board(m, solid):
    """board with its faces separate, so the page can put the copper picture on them"""
    b = solid.bounding_box(); up = [f for f in solid.faces() if abs(f.normal_at().Z) > .99]; rest = [f for f in solid.faces() if abs(f.normal_at().Z) <= .99]
    def flat(fs, mat):
        p, n, _, _ = tri(Compound(fs), mat); q = p.reshape(-1, 3); uv = np.c_[(q[:, 0] - b.min.X) / b.size.X, (q[:, 1] - b.min.Y) / b.size.Y].reshape(-1, 6); return p, n, uv, mat
    top = [f for f in up if f.center().Z > b.center().Z]; bot = [f for f in up if f.center().Z <= b.center().Z]
    # face direction decides the shading normal
    ts = []
    for fs, mat, sg in ((top, "art-battery", 1), (bot, "art-skin", -1)):
        p, n, uv, _ = flat(fs, mat); n = np.tile([0, 0, sg], (len(p), 3)).astype(float); ts.append((p, n, uv, mat))
    ts.append(tri(Compound(rest), "edge")); return ts, b

def air():
    import air as A
    m = Model(); P = A.load(); sys.path.insert(0, os.path.join(ROOT, "case", "air")); import parts as AP
    step = import_step(A.SRC); rb = [c for c in step.children if c.label == "routed_board"][0]; pcb = [c for c in rb.children if "PCB" in c.label][0].moved(rb.location); z = pcb.bounding_box()
    m.add([tri(P["shell_top"], "shell")], id="shell_top", name="Top shell", spec="Printed resin, 0.8 mm walls", layer="shell-top"); m.add([tri(P["shell_bottom"], "shell2")], id="shell_bottom", name="Bottom shell", spec="Printed resin; clear resin fills the light openings", layer="shell-bottom")
    for k, n, l in (("E2", "Finger contact for the ECG", "plates-top"), ("RST", "Reset plate, for the dock", "plates-top"), ("VBUS", "Charge plate, +5 V", "plates-top"), ("GND", "Charge plate, ground", "plates-top"), ("E1", "Skin contact E1, ECG", "plates-skin"), ("E3", "Skin contact E3, ECG", "plates-skin")):
        s = P["contact_" + k]; b = s.bounding_box(); m.add([tri(s, "steel")], id="plate " + k, name=n, spec=f"316L stainless plate, {b.size.X:.1f} x {b.size.Y:.1f} mm", layer=l)
    m.add([tri(P["temp_slug"], "steel")], id="temp rod", name="Temperature rod", spec="316L stainless, 1.6 x 0.8 mm; carries skin heat to U5", layer="slug"); m.add([tri(P["cell_3x10x20"], "cell")], id="battery", name="Battery space", spec="LiPo up to 3 x 10 x 20 mm with its protection board. No cell found to buy yet", layer="battery")
    m.add([tri(P["motor"], "motor")], id="motor", name="Vibration motor", spec="LCM0720A3134F, 7 mm coin", layer="motor")
    t, b = board(m, pcb); m.add(t, id="board", name="Circuit board", spec="28.8 x 14 x 0.8 mm, 6 layers, 85 parts", layer="board"); artwork("air", b.min.X, b.max.X, b.min.Y, b.max.Y)
    import extras as X
    resin, epoxy = X.air_fills(P); m.add([tri(q, "clear") for k, q in resin.items() if k != "status"], id="clear resin", name="Clear resin windows", spec="UV resin poured into the three light openings", layer="slug"); m.add([tri(resin["status"], "clear")], id="light window", name="Status light window", spec="Clear resin, 1.2 mm", layer="shell-top")
    m.add([tri(q, "shell2") for q in epoxy.values()], id="slot epoxy", name="Epoxy in the plate slots", spec="Holds the skin plates and seals the wire slots", layer="plates-skin")
    zp = P["shell_bottom"].bounding_box().min.Z; boxes = {k: v[1] for k, v in AP.bodies(rb.location.position.Z).items()}; electronics(m, "air", rb, boxes, z.center().Z)
    m.save("air", size=[34.8, 16.5, 8.3])

def standard():
    import standard as S, pod as P
    m = Model(); step = P.board_step(); pcb = [c for c in step.children if c.label.endswith("PCB")][0].moved(step.location); z = pcb.bounding_box()
    m.add([tri(S.shell, "shell")], id="top shell", name="Top shell", spec="Printed resin, lugs for a 20 mm strap", layer="shell-top"); m.add([tri(S.cover, "shell2")], id="bottom cover", name="Bottom cover", spec="Printed resin, opaque", layer="shell-bottom"); m.add([tri(S.win, "clear"), tri(S.led, "clear")], id="windows", name="Two clear windows", spec="Printed clear resin, 12 x 10 mm", layer="window")
    m.add([tri(S.finger, "steel")], id="finger contact", name="Finger contact for the ECG", spec="316L stainless, turned", layer="plates-top"); m.add([tri(S.ring, "rubber")], id="O-ring", name="Seal", spec="0.9 mm nitrile cord, 104 mm", layer="ring")
    NM = {"contact E1": "Skin contact E1, ECG", "contact E3": "Skin contact E3, ECG", "temp slug": "Temperature slug"}
    for k, s in S.metal.items(): m.add([tri(s, "copper" if k == "temp slug" else "steel")], id=k, name=NM.get(k, "Dock pin, " + k[5:]), spec="Copper, plated" if k == "temp slug" else "316L stainless, turned", layer="plates-skin")
    for i, s in enumerate(S.screws): m.add([tri(s, "steel")], id=f"screw {i + 1}", name="Screw", spec="M1.4 self-tapping", layer="screws")
    m.add([tri(S.battery, "cell")], id="battery", name="Battery", spec="LiPo 502030, 250 mAh, with protection board", layer="battery"); m.add([tri(S.inn["motor"], "motor")], id="motor", name="Vibration motor", spec="VC0825B002F, 8 x 2.5 mm", layer="motor")
    t, b = board(m, pcb); m.add(t, id="board", name="Circuit board", spec="30.8 x 22 x 0.8 mm, 4 layers, 85 parts", layer="board"); artwork("standard", b.min.X, b.max.X, b.min.Y, b.max.Y)
    boxes = {}
    for r, s in list(S.parts.items()) + [("U1", S.inn["module"])]: q = s.bounding_box(); boxes[r] = (q.min.X, q.max.X, q.min.Y, q.max.Y, q.min.Z, q.max.Z)
    electronics(m, "standard", step, boxes, z.center().Z)
    m.save("standard", size=[40, 26, 11.1])
if __name__ == "__main__":
    for w in sys.argv[1:] or ("air", "standard"): globals()[w]()
