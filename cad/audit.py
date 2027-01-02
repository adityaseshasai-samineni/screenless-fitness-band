"""Checks that the pictures and the web models show the real design, complete. Run: python cad/audit.py  (after web.py)"""
import json, math, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path[:0] = [HERE, os.path.join(ROOT, "case")]; sys.argv = sys.argv[:1]
import re, boards, render, extras as X, pod as SP
from build123d import *
bad = 0
def ok(c, t):
    global bad; bad += not c; print("ok  " if c else "BAD ", t)
def pads(which):
    """wire and contact pads: name -> x, y, w, h, net, face"""
    t = open(os.path.join(ROOT, which, boards.BOARDS[which]["pcb"])).read(); out = {}
    for b in boards.blocks(t, "footprint"):
        ref = re.search(r'"Reference" "([^"]+)"', b)[1]; a = re.search(r"\n\t\t\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)", b); r = math.radians(float(a[3] or 0))
        if not re.match(r"(J|E|TP|LED|BT|M)\d", ref): continue
        for p in re.finditer(r'\(pad "([^"]*)".*?\(at ([-\d.]+) ([-\d.]+)[^)]*\)\s*\(size ([-\d.]+) ([-\d.]+)\)(.*?)(?=\(pad |\Z)', b, re.S):
            x, y = float(p[2]), float(p[3]); n = re.search(r'\(net (?:\d+ )?"([^"]*)"', p[6]); out[f"{ref}.{p[1]}"] = (float(a[1]) + x * math.cos(r) + y * math.sin(r) - 130, 100 - float(a[2]) + x * math.sin(r) - y * math.cos(r), float(p[4]), float(p[5]), n and n[1], "skin" if '(layer "B.Cu"' in b else "battery")
    return out
for w in ("air", "standard"):
    pos, bom = boards.load(boards.BOARDS[w]); J = json.load(open(os.path.join(ROOT, "docs", "models", w + ".json"))); web = {p["id"]: p for p in J["parts"] if p.get("side")}; ren = {r for r, *_ in render.electronics(w)}
    ok(set(web) == ren == set(bom) and len(bom) == 85, f"{w}: the {len(bom)} parts of the factory list are all in the web model and in the pictures")
    far = max(math.hypot((p["lo"][0] + p["hi"][0]) / 2 - (float(pos[r]["PosX"]) - 130), (p["lo"][1] + p["hi"][1]) / 2 - (float(pos[r]["PosY"]) + 100)) for r, p in web.items()); ok(far < .7, f"{w}: every part sits at its factory position (largest body-centre offset {far:.2f} mm)")
    side = [r for r in web if (web[r]["side"] == "skin") != (pos[r]["Side"] == "bottom")]; ok(not side, f"{w}: every part is on the right face {side}")
p = pads("standard"); net = {"dock +5V": ("J1.1", "VBUS"), "dock GND": ("J1.2", "GND"), "dock RESET": ("J4.1", "RST")}
for k, (x, y) in SP.DOCK_PINS.items(): q = p[net[k][0]]; ok(abs(q[0] - x) < q[2] / 2 and abs(q[1] - y) < q[3] / 2 and net[k][1] in q[4] and q[5] == "skin", f"standard {k}: pin at {x}, {y} is over pad {net[k][0]}, net {q[4]}")
import air as A
P = A.load(); p = pads("air"); net = {"+5 V": ("VBUS", "J1.1", "VBUS"), "GND": ("GND", "J1.2", "GND"), "RESET": ("RST", "TP9.1", "RST")}
for k, (x, y) in X.AIR_POGO.items(): b = P["contact_" + net[k][0]].bounding_box(); q = p[net[k][1]]; ok(b.min.X + .3 <= x <= b.max.X - .3 and b.min.Y + .3 <= y <= b.max.Y - .3 and net[k][2] in q[4], f"air {k}: spring pin lands on its plate; the plate's wire goes to {net[k][1]}, net {q[4]}")
resin, epoxy = X.air_fills(P); vol = lambda a, b: sum(s.volume for s in (a & b).solids()) if (a & b) else 0
FULL = import_step(os.path.join(X.STEPS, "snap_dummy.step")); names = [k for k in P if k[:5] == "shell" or k[:7] == "contact" or k in ("temp_slug", "motor", "cell_3x10x20") or re.match(r"(U|D|PD|LED)\d", k)]
for k, f in [("resin " + k, f) for k, f in resin.items()] + [("epoxy " + k, f) for k, f in epoxy.items()]: hit = {n: round(vol(f, P[n]), 4) for n in names if vol(f, P[n]) > .002}; out = f.volume - vol(f, FULL); ok(f.volume > .1 and not hit and out < .002, f"air {k}: {f.volume:.2f} mm3, touches no other part {hit}, nothing sticks out of the pod")
W = {p["id"]: p for p in json.load(open(os.path.join(ROOT, "docs", "models", "air.json")))["parts"]}
for r, k in dict(D1="LED", D2="LED", PD1="PD12", PD2="PD12", PD3="PD34", PD4="PD34").items(): q, a = W[r], X.APERT[k]; ox, oy = min(q["hi"][0], a[1]) - max(q["lo"][0], a[0]), min(q["hi"][1], a[3]) - max(q["lo"][1], a[2]); f = max(0, ox) * max(0, oy) / ((q["hi"][0] - q["lo"][0]) * (q["hi"][1] - q["lo"][1])); ok(f > .9, f"air {r}: {100 * f:.0f}% of it is under its clear window")
q = W["LED1"]; ok(math.hypot((q["lo"][0] + q["hi"][0]) / 2 + 6.9, (q["lo"][1] + q["hi"][1]) / 2 - 5.3) < .3, "air status light is under its window")
print("known gap: the standard band's status light LED1 has no opening in the case, so it cannot be seen"); print("RESULT:", "all checks passed" if not bad else f"{bad} FAILED"); sys.exit(bool(bad))
