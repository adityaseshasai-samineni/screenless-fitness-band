"""Component maps of both circuit boards, drawn from the placement files, and the parts tables of make_it_real.md.
Run: python cad/boards.py   (Python with matplotlib)"""
import csv, math, os, re, sys, json
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle
from matplotlib.backends.backend_pdf import PdfPages
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)

BODY = {  # package -> body x, y in mm at rotation 0
 "C_0201": (.6, .3), "R_0201": (.6, .3), "C_0402": (1, .5), "R_0402": (1, .5), "D_0402": (1, .6), "C_0603": (1.6, .8), "L_0603": (1.6, .8),
 "C_0805": (2, 1.25), "L_0805": (2, 1.25), "D_SOD-123F": (3.6, 1.8), "D_SOD-123": (3.8, 1.6), "D_SOD-882": (1, .6), "SOT-23": (2.5, 2.9),
 "SOT-563": (1.6, 1.6), "SOT-363": (2.2, 2.1), "WSON-8": (6.1, 5.1), "QFN-32": (5, 5), "WLCSP-33": (3.11, 2.14), "WLCSP-35": (3.08, 2.38),
 "WSON-6": (2, 2), "Bosch": (3, 2.5), "OSRAM_SFH7016": (1.85, 1.65), "OSRAM_SFH2703": (3.2, 2), "LED_RGB": (1.6, 1.6), "X2-DFN": (1, .6),
 "USON-8": (4, 3), "ISP2454": (8, 8)}
JOB = {  # what each main part does
 "U1": "Radio module: processor and Bluetooth", "U2": "Charger, power supply and battery gauge", "U3": "Light-sensor and ECG chip",
 "U4": "Power supply for the green/red/infrared LEDs", "U5": "Skin temperature sensor", "U6": "Motion sensor", "U7": "Memory for the logs",
 "D1": "Green, red and infrared LEDs", "D2": "Green, red and infrared LEDs", "PD1": "Light sensor", "PD2": "Light sensor", "PD3": "Light sensor",
 "PD4": "Light sensor", "LED1": "Status light", "L1": "Coil for the power chip", "L2": "Coil for the LED supply", "D3": "Blocks reversed dock power",
 "D4": "Protects the motor switch", "Q1": "Motor switch", "Q2": "Cuts the LEDs while charging", "Q3": "Cuts the LEDs while charging",
 "TVS1": "Static and surge protection, dock power", "TVS2": "Static protection, ECG", "TVS3": "Static protection, ECG", "TVS4": "Static protection, ECG",
 "TVS5": "Static protection, reset", "R2": "Thermistor (battery temperature)"}
COL = (("U", "#9ec5e8"), ("PD", "#f4c27a"), ("D", "#f2a7a0"), ("LED", "#f2a7a0"), ("Q", "#c9b3e6"), ("TVS", "#c9b3e6"), ("L", "#b9d8a8"),
       ("C", "#e6e6e6"), ("R", "#d5dde6"))
BOARDS = {"standard": dict(dir="standard", pcb="band.kicad_pcb", pos="band_pos_all.csv", bom="band_bom_full.csv", name="Standard band", scale=7.0),
          "air": dict(dir="air", pcb="air.kicad_pcb", pos="air_pos_all.csv", bom="air_bom_jlc.csv", name="Air-size band", scale=8.4)}

JOBS = {("standard", "Q2"): "Cuts the LEDs while charging; dock reset", ("air", "Q3"): "Dock reset switch"}
def job(which, r): return JOBS.get((which, r), JOB[r])

def key(r):
    m = re.match(r"([A-Z]+)(\d+)", r); return m[1], int(m[2])

def load(b):
    d = os.path.join(ROOT, b["dir"], "fab")
    pos = {r["Ref"]: r for r in csv.DictReader(open(os.path.join(d, b["pos"])))}
    bom = {}
    for r in csv.DictReader(open(os.path.join(d, b["bom"]))):
        for ref in r["Designator"].split(","):
            bom[ref.strip()] = r
    missing = set(bom) - set(pos)
    assert not missing, missing
    return pos, bom

def blocks(txt, name):
    """top-level s-expressions (name ...) of a KiCad file"""
    for m in re.finditer(r"\n\t\(" + name + r"[\s\n]", txt):
        i = m.start() + 2; depth = 0; j = i; q = False
        while True:
            c = txt[j]
            if c == '"' and txt[j - 1] != "\\": q = not q
            elif not q and c == "(": depth += 1
            elif not q and c == ")":
                depth -= 1
                if depth == 0: break
            j += 1
        yield txt[i:j + 1]

def pt(s, n):
    m = re.search(r"\(" + n + r" ([-\d.]+) ([-\d.]+)\)", s); return float(m[1]), -float(m[2])

def outline(path):
    txt = open(path).read(); out = []
    for kind in ("gr_line", "gr_arc", "gr_circle", "gr_rect"):
        for s in blocks(txt, kind):
            if '"Edge.Cuts"' not in s: continue
            if kind == "gr_line": a, b = pt(s, "start"), pt(s, "end"); out.append([a, b])
            elif kind == "gr_circle":
                c, e = pt(s, "center"), pt(s, "end"); r = math.dist(c, e)
                out.append([(c[0] + r * math.cos(t / 40 * math.tau), c[1] + r * math.sin(t / 40 * math.tau)) for t in range(41)])
            elif kind == "gr_rect":
                (x0, y0), (x1, y1) = pt(s, "start"), pt(s, "end"); out.append([(x0, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0)])
            else:
                (ax, ay), (bx, by), (cx, cy) = pt(s, "start"), pt(s, "mid"), pt(s, "end")
                d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by))
                ux = ((ax**2 + ay**2) * (by - cy) + (bx**2 + by**2) * (cy - ay) + (cx**2 + cy**2) * (ay - by)) / d
                uy = ((ax**2 + ay**2) * (cx - bx) + (bx**2 + by**2) * (ax - cx) + (cx**2 + cy**2) * (bx - ax)) / d
                r = math.hypot(ax - ux, ay - uy); t0, tm, t1 = (math.atan2(y - uy, x - ux) for x, y in ((ax, ay), (bx, by), (cx, cy)))
                sweep = (t1 - t0) % math.tau
                if (tm - t0) % math.tau > sweep: sweep -= math.tau
                out.append([(ux + r * math.cos(t0 + sweep * k / 24), uy + r * math.sin(t0 + sweep * k / 24)) for k in range(25)])
    return out

def pads(path):
    """wire and contact pads: ref -> [(x, y, w, h, round, side)]"""
    out = {}
    for s in blocks(open(path).read(), "footprint"):
        ref = re.search(r'\(property "Reference" "([^"]+)"', s)[1]
        if not re.match(r"(BT|E|J|M|TP)\d", ref): continue
        m = re.search(r"\n\t\t\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)", s); fx, fy, fr = float(m[1]), float(m[2]), float(m[3] or 0)
        side = "bottom" if re.search(r'\(layer "B\.Cu"\)', s[:400]) else "top"
        for p in re.finditer(r'\(pad "([^"]*)" (\w+) (\w+)\s*\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)\s*\(size ([-\d.]+) ([-\d.]+)\)', s):
            x, y, pr, w, h = float(p[4]), float(p[5]), float(p[6] or 0), float(p[7]), float(p[8]); a = math.radians(fr)
            if round(pr) % 180 == 90: w, h = h, w
            out.setdefault(ref, []).append((fx + x * math.cos(a) + y * math.sin(a), -(fy - x * math.sin(a) + y * math.cos(a)), w, h, p[3] == "circle", side))
    return out

def draw(which, side, pdf):
    b = BOARDS[which]; pos, bom = load(b); path = os.path.join(ROOT, b["dir"], b["pcb"]); S = b["scale"]
    edge = outline(path); xs = [p[0] for l in edge for p in l]; ys = [p[1] for l in edge for p in l]
    cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2; W, H = max(xs) - min(xs), max(ys) - min(ys)
    flip = -1 if side == "bottom" else 1                       # the skin side is drawn as you see it, turned over
    ox = -flip * 2.4 if which == "standard" and side == "top" else 0      # room for the overhanging radio module
    X = lambda x: flip * (x - cx) + ox; Y = lambda y: y - cy
    fig = plt.figure(figsize=(420 / 25.4, 297 / 25.4)); w, h = 268, 232
    ax = fig.add_axes([10 / 420, 34 / 297, w / 420, h / 297]); ax.set_xlim(-w / 2 / S, w / 2 / S); ax.set_ylim(-h / 2 / S, h / 2 / S); ax.axis("off")
    for l in edge: ax.plot([X(p[0]) for p in l], [Y(p[1]) for p in l], color="#1b5e20", lw=1.8, solid_capstyle="round")
    here = []
    for ref, ps in pads(path).items():
        for x, y, pw, ph, rnd, sd in ps:
            if sd != side: continue
            ax.add_patch(Circle((X(x), Y(y)), pw / 2, fc="#ffe9a8", ec="#a07800", lw=.7) if rnd else Rectangle((X(x) - pw / 2, Y(y) - ph / 2), pw, ph, fc="#ffe9a8", ec="#a07800", lw=.7))
        ps = [p for p in ps if p[5] == side]
        if ps:
            here.append(ref); mx, my = sum(p[0] for p in ps) / len(ps), sum(p[1] for p in ps) / len(ps)
            for p in (ps if len(ps) > 1 and math.dist(ps[0][:2], ps[-1][:2]) > 1.2 else [(mx, my, 1, 1)]):
                ax.text(X(p[0]), Y(p[1]), ref, ha="center", va="center", fontsize=5.5 if ref[:2] == "TP" else 7, color="#5d4500", zorder=6)
    for ref, r in pos.items():
        if r["Side"] != side or re.match(r"(BT|E|J|M|TP)\d", ref): continue
        fit = ref in bom; x, y, rot = float(r["PosX"]), float(r["PosY"]), float(r["Rot"])
        if r["Package"].startswith("Holyiot"):
            # 22.3 x 15.5 mm, antenna end 5.5 mm over the board edge; the board stops where the antenna strip starts
            x1 = max(xs) + 5.5; bw, bh, x, y = 22.3, 15.5, x1 - 11.15, cy
            ax.add_patch(Rectangle((min(X(max(xs)), X(x1)), Y(cy) - bh / 2), 5.5, bh, fc="none", ec="#1f5c99", lw=.8, hatch="///", alpha=.5, zorder=2))
        else:
            bw, bh = next(v for k, v in BODY.items() if r["Package"].startswith(k))
            if round(rot) % 180 == 90: bw, bh = bh, bw
        ax.add_patch(Rectangle((X(x) - bw / 2, Y(y) - bh / 2), bw, bh, fc=next(c for k, c in COL if ref.startswith(k)) if fit else "white",
                               ec="#333" if fit else "#999", lw=.7, ls="-" if fit else ":", alpha=.35 if r["Package"].startswith("Holyiot") else 1, zorder=1 if r["Package"].startswith("Holyiot") else 3))
        big = min(bw, bh) >= 1.9 and ref in JOB
        name = {"ADPD4101BCBZR7": "ADPD4101", "TMP117AIDRVR": "TMP117", "W25Q128JWPIQ": "W25Q128JW", "W25Q64JWUUIQ": "W25Q64JW"}.get(r["Val"], r["Val"].split(" ")[0])
        if ref in ("D1", "D2"): name = "SFH7016"
        lab = ref + ("\n" + name if big and ref[0] in "UP" else ""); v = bh > bw * 1.25
        size = min(8.5, 10.5 if big else 99, .62 * S * 2.83 * min(bw, bh) / (1 + .25 * lab.count("\n")), 1.35 * S * 2.83 * max(bw, bh) / max(len(q) for q in lab.split("\n")))
        if r["Package"].startswith("Holyiot"):
            ax.text(X(max(xs) - 8.4), Y(cy), "U1\nYJ-18039 radio module\n(processor and Bluetooth)\n\nhatched: antenna end,\nhangs 5.5 mm over the edge", ha="center", va="center", fontsize=9, color="#1f3f66", zorder=7); continue
        ax.text(X(x), Y(y), lab, ha="center", va="center", fontsize=max(3.6, size), rotation=90 if v and "\n" not in lab else 0, zorder=5, color="#111" if fit else "#888")
    y0 = Y(min(ys)) - 1.6; ax.annotate("", (-W / 2 + ox, y0), (W / 2 + ox, y0), arrowprops=dict(arrowstyle="<->", lw=.7)); ax.text(ox, y0 - .25, f"{W:.1f} mm", ha="center", va="top", fontsize=9)
    xl = (-W / 2 - .7 + ox) if flip == 1 else (W / 2 + .7); ax.annotate("", (xl, -H / 2), (xl, H / 2), arrowprops=dict(arrowstyle="<->", lw=.7)); ax.text(xl - .25 if flip == 1 else xl + .25, 0, f"{H:.1f} mm", rotation=90, ha="right" if flip == 1 else "left", va="center", fontsize=9)
    face = "SKIN SIDE (seen from the skin)" if side == "bottom" else "BATTERY SIDE (seen from above)"
    fig.text(12 / 420, 283 / 297, f"{b['name']}: circuit board, {face}", fontsize=16, weight="bold")
    fig.text(12 / 420, 276 / 297, f"Drawn {S:g} times real size, from {b['dir']}/fab. Dotted, empty = not fitted. Yellow = pads for wires, contacts and testing. For pin 1 and rotation use fab/ and the board pictures.", fontsize=8.5, color="#444")
    # table
    rows, main = [], sorted((r for r in pos if r in bom and pos[r]["Side"] == side and r in JOB), key=lambda r: ("U PD D LED L Q TVS R".split().index(key(r)[0]), key(r)[1]))
    for r in main: rows.append((r, bom[r]["Comment"] if which == "standard" else re.sub(r" \(.*| #\d", "", bom[r]["Comment"]), job(which, r)))
    group = {}
    for r in sorted((r for r in pos if r in bom and pos[r]["Side"] == side and r not in JOB), key=key):
        group.setdefault((re.sub(r"\s*[\(\[].*", "", pos[r]["Val"]) + "  " + r"".join(re.findall(r"_(\d{4})_", pos[r]["Package"])), "Capacitor" if r[0] == "C" else "Resistor"), []).append(r)
    ty = 266
    def line(a, c, d, bold=False):
        nonlocal ty
        import textwrap
        aa, cc, dd = (textwrap.wrap(t, n) or [""] for t, n in ((a, 17), (c, 22), (d, 38)))
        for i in range(max(len(aa), len(cc), len(dd))):
            for t, x in ((aa, 284), (cc, 318), (dd, 355)):
                if i < len(t): fig.text(x / 420, ty / 297, t[i], fontsize=7, weight="bold" if bold or x == 284 else "normal", va="top")
            ty -= 3.15
        ty -= .75
    line("Marked", "Part", "What it does", True)
    for r in rows: line(*r)
    ty -= 2; line("Marked", "Value, size", "Kind", True)
    for (v, k), refs in group.items(): line(", ".join(refs), v, k)
    names = {"BT1": "Battery wires: + and -", "M1": "Motor wires", "E1": "Skin contact (ECG)", "E3": "Skin contact (ECG)", "E2": "Finger contact wire (ECG)",
             "J1": "Dock power: + and -", "J4": "Dock reset", "J3": "Programming plug (TC2030-NL)"}
    ty -= 2; line("Pads", "", "", True)
    for r in sorted((r for r in here if r in names), key=key): line(r, "", names[r])
    if any(r[:2] == "TP" for r in here): line("TP…", "", "Test points" + (" (TP9: dock reset wire)" if "TP9" in here else ""))
    assert ty > 8, ("table too long", ty)
    pdf.savefig(fig); out = os.path.join(HERE, f"{which}-board-{'skin' if side == 'bottom' else 'battery'}-side.png"); fig.savefig(out, dpi=170); plt.close(fig)
    drawn = [r for r in pos if r in bom and pos[r]["Side"] == side]; listed = {r for r, *_ in rows} | {q for v in group.values() for q in v}
    assert listed == set(drawn); print(which, side, len(drawn), "fitted parts drawn and listed;", f"{W:.2f} x {H:.2f} mm")

def tables(which):
    """markdown parts table for make_it_real.md"""
    pos, bom = load(BOARDS[which]); seen, out, n = [], ["| Marked on the board | Qty | Part number or value | Size | What it is | Factory code (LCSC) |", "|---|---|---|---|---|---|"], 0
    order = "U PD D LED L Q TVS R C".split()
    for ref in sorted(bom, key=lambda r: (order.index(key(r)[0]), key(r)[1])):
        r = bom[ref]
        if any(r is s for s in seen): continue
        seen.append(r); refs = sorted((q.strip() for q in r["Designator"].split(",")), key=key); n += len(refs)
        vals = re.sub(r"\s*[\(\[].*", "", pos[refs[0]]["Val"]); size = "".join(re.findall(r"_(\d{4})_", pos[refs[0]]["Package"])) or pos[refs[0]]["Package"].split("_")[0].replace("Holyiot", "module").replace("ISP2454", "module").replace("OSRAM", "SMD").replace("Bosch", "LGA-14").replace("LED", "SMD").replace("D", "D")
        kind = {"C": "Capacitor", "R": "Resistor"}.get(key(refs[0])[0], "")
        what = "; ".join(dict.fromkeys(job(which, q) for q in refs)) if refs[0] in JOB else f"{kind} {vals}"
        if size == "D": size = "-".join(pos[refs[0]]["Package"].split("_")[1:])
        code = r["LCSC Part #"] or CODE.get((which, refs[0]), "to be picked")
        out.append(f"| {', '.join(refs)} | {len(refs)} | {re.sub(r' #\d', '', r['Comment'])} | {size} | {what} | {code} |")
    return "\n".join(out), n

NO = "**buy separately**"
CODE = {("standard", "U1"): NO, ("standard", "U3"): NO, ("standard", "U4"): NO, ("standard", "U5"): NO,
        **{("air", r): NO for r in ("U1", "U3", "U4", "U5")}, ("air", "D1"): "C2900452", ("air", "D2"): "C2900452", ("air", "PD1"): "C5174809", ("air", "U2"): "C25346894",
        ("air", "U6"): "C2836813", ("air", "U7"): "C6604692", ("air", "L2"): "C5832302", ("air", "LED1"): "C60105", ("air", "Q1"): "C154728", ("air", "Q2"): "1 left on 27 Dec",
        ("air", "D3"): "none in stock", ("air", "D4"): "none in stock", ("air", "TVS1"): "C48260", ("air", "TVS5"): "C48260", ("air", "TVS2"): "C436349", ("air", "R7"): "C423658", ("air", "C35"): "C6119763"}

if __name__ == "__main__":
    for which in BOARDS:
        with PdfPages(os.path.join(HERE, f"{which}-board-components.pdf"), metadata={"Title": f"{BOARDS[which]['name']}: board components", "CreationDate": None}) as pdf:
            for side in ("top", "bottom"): draw(which, side, pdf)
