"""CAD sheets and 3D files of the Air-size band: case sizes and metal plates. Run case/air/shell.py first, then: python cad/air.py"""
import os, shutil
HERE = os.path.dirname(os.path.abspath(__file__))
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
from build123d import *
from hlr import view, spot, dim, note, sheet

SRC = os.path.join(HERE, "..", "case", "air", "exports", "assembly.step")
def load():
    a = import_step(SRC); return {c.label: c for c in a.children}
def main():
    p = load(); shutil.copy(SRC, os.path.join(HERE, "air-assembly.step")); os.makedirs(os.path.join(HERE, "metal"), exist_ok=True)
    pdf = PdfPages(os.path.join(HERE, "air-case.pdf"), metadata={"Title": "Air-size band: case", "CreationDate": None})
    def done(f, name): pdf.savefig(f); f.savefig(os.path.join(HERE, name), dpi=170); plt.close(f); print(name)
    body = Compound([p["shell_bottom"], p["shell_top"]]); bb = body.bounding_box(); L, W, H = bb.size; plates = {k[8:]: c for k, c in p.items() if k.startswith("contact_")}
    f, ax = sheet(plt, "Air-size band: case sizes (mm)", "Drawn 4 times real size. For making the parts use the STEP and STL files in case/air/print; this sheet is for checking them. On hold: no battery found yet.")
    S = 4.0; sc = lambda s: s.scale(S); v = dict(top=((0, 0, 1), (0, 1, 0), (112, 200)), front=((0, -1, 0), (0, 0, 1), (112, 100)), side=((1, 0, 0), (0, 0, 1), (305, 100)), skin=((0, 0, -1), (0, 1, 0), (305, 200)))
    q = lambda k, *c: spot([S * x for x in c], *v[k])
    view(ax, sc(Compound([body] + [plates[k] for k in ("E2", "RST", "VBUS", "GND")])), *v["top"]); view(ax, sc(body), *v["front"]); view(ax, sc(body), *v["side"]); view(ax, sc(Compound([body, plates["E1"], plates["E3"], p["temp_slug"]])), *v["skin"])
    for k, t in (("top", "Finger side"), ("skin", "Skin side")): ax.text(v[k][2][0], v[k][2][1] - 46, t, ha="center", fontsize=10, weight="bold")
    for k, t in (("front", "Long side"), ("side", "Antenna end")): ax.text(v[k][2][0], v[k][2][1] - 12, t, ha="center", fontsize=10, weight="bold")
    x0, x1, y0, y1 = bb.min.X, bb.max.X, bb.min.Y, bb.max.Y
    dim(ax, q("top", x0, 0, 0), q("top", x1, 0, 0), 242, f"{L:.1f}"); dim(ax, q("top", 0, y0, 0), q("top", 0, y1, 0), 30, f"{W:.1f}", True); dim(ax, q("front", 0, 0, 0), q("front", 0, 0, H), 30, f"{H:.1f}", True); dim(ax, q("side", 0, y0, 5), q("side", 0, y1, 5), 142, f"{W:.1f}")
    c = lambda k: plates[k].bounding_box().center()
    for i, (k, t) in enumerate((("E2", "E2 finger contact"), ("RST", "RESET"), ("VBUS", "Charge +"), ("GND", "Charge -"))): note(ax, q("top", c(k).X, c(k).Y, H), (24 + 46 * i, 256), t, 7.5)
    note(ax, q("skin", c("E1").X, c("E1").Y, 0), (368, 250), "E1 skin contact", 7.5); note(ax, q("skin", c("E3").X, c("E3").Y, 0), (232, 250), "E3 skin contact", 7.5); note(ax, q("skin", -4.25, 0, 0), (300, 250), "temperature rod, 1.6 dia.", 7.5)
    ax.text(14, 62, "Metal plates (flat outline, 316L sheet; DXF files in cad/metal). Drawn 6 times real size. E2, RST, VBUS and GND are bent slightly to follow the curved top.", fontsize=9, weight="bold")
    for i, (k, s) in enumerate(plates.items()):
        b = s.bounding_box(); S6 = 6; cx, cy = 36 + 62 * i, 34; o = s.moved(Location((-b.center().X, -b.center().Y, -b.min.Z)))
        ax.add_patch(plt.Rectangle((cx - b.size.X * S6 / 2, cy - b.size.Y * S6 / 2), b.size.X * S6, b.size.Y * S6, fc="#e3e6ea", ec="#222", lw=1))
        thick = {"E1": .2, "E3": .2, "E2": .3, "RST": .2, "VBUS": .3, "GND": .3}[k]
        ax.text(cx + b.size.X * 3 + 4, cy, f"{k}\n{b.size.X:.1f} x {b.size.Y:.1f}\n{thick} thick", fontsize=8, va="center")
        face = o.faces().sort_by(lambda z: z.area)[-1]; w = face.outer_wire()
        pts = [Vector(q.X, q.Y, 0) for q in w.positions([j / 240 for j in range(240)])]       # the finger-side plates follow the curved top: flat outline as seen from above
        e = ExportDXF(unit=Unit.MM); e.add_shape(Polyline(*pts, close=True).edges()); e.write(os.path.join(HERE, "metal", f"air_plate_{k}.dxf")); print(k, [round(x, 2) for x in b.size])
    ax.text(14, 8, "The solder tab or wire that goes through the slot to the board is not drawn: its shape is not designed yet. Temperature rod: 316L, 1.6 dia. x 0.8 long.", fontsize=8.5)
    done(f, "air-case-sizes.png"); pdf.close()
if __name__ == "__main__": main()
