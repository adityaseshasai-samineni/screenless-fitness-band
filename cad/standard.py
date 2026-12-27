"""CAD sheets and 3D files of the standard band: case sizes, metal parts, labelled assembly.
Run: python cad/standard.py   (Python with build123d and matplotlib)"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [os.path.join(HERE, "..", "case"), HERE]
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
from build123d import *
import pod as P
from pod import box, cyl
from hlr import view, spot, dim, note, sheet

# finger contact: fits the hole and seat in the top shell. Flange inside, boss 0.05 proud outside
FC_FL_D, FC_FL_T, FC_D = 5.0, .35, 3.1
zi = P.z_inner_top + P.CONTACT_POCKET_DEPTH - FC_FL_T
finger = cyl(*P.TOP_CONTACT, FC_FL_D, zi, zi + FC_FL_T) + cyl(*P.TOP_CONTACT, FC_D, zi, P.H + .05)
shell, cover, win, led = P.make_shell(), P.make_cover(), P.make_window(), P.make_window_led()
inn, metal = P.internals(), P.metal()
battery = box(P.BAT_X - P.BAT[0] / 2, P.BAT_X1, -P.BAT[1] / 2, P.BAT[1] / 2, P.z_bat_bot, P.z_bat_top)
for n, a, b in (("shell", finger, shell), ("battery + swell room", finger, inn["battery"])):
    v = P.vol_int(a, b); print(f"finger contact against {n}: {v:.4f} mm3"); assert v < .005
gr = lambda e, z0, z1: P.rr(2 * P.OR_HALF[0] + e, 2 * P.OR_HALF[1] + e, P.OR_RAD + e / 2, z0, z1)
ring = gr(.9, .35, 1.25) - gr(-.9, .3, 1.3)
parts = {p[0]: P.part_solid(p) for p in P.board_parts() if p[0] not in P.NOT_FITTED and p[0] != "U1"}
screws = [cyl(-P.BOSS_XY[0], s * P.BOSS_XY[1], 2.4, 0, .55) + cyl(-P.BOSS_XY[0], s * P.BOSS_XY[1], 1.4, .5, 4) for s in (1, -1)]

def main():
    # ---- 3D assembly with every part named
    kids = []
    def add(s, label, color):
        s = Compound(s.solids()) if len(s.solids()) > 1 else s.solids()[0]; s.label = label; s.color = Color(*color); kids.append(s)
    add(shell, "top shell", (.25, .3, .35, .5)); add(cover, "bottom cover", (.2, .2, .2)); add(win, "window plate (clear)", (.7, .9, 1, .4)); add(led, "window over the LEDs (clear)", (.7, .9, 1, .4))
    add(inn["pcb"], "circuit board", (.1, .4, .15)); add(inn["module"], "U1 YJ-18039 radio module", (.5, .6, .7)); add(battery, "battery 502030 250 mAh", (.75, .75, .78))
    add(inn["motor"], "motor VC0825B002F", (.6, .6, .6)); add(ring, "O-ring cord 0.9 mm", (.1, .1, .1)); add(finger, "finger contact (316L)", (.8, .8, .8))
    for k, m in metal.items(): add(m, {"contact E1": "skin contact E1 (316L)", "contact E3": "skin contact E3 (316L)", "temp slug": "temperature slug (copper)"}.get(k, k + " pin (steel)"), (.85, .65, .4) if k == "temp slug" else (.8, .8, .8))
    for i, s in enumerate(screws): add(s, f"screw M1.4 {i + 1}", (.6, .6, .6))
    for r, s in sorted(parts.items()): add(s, r, (.3, .3, .3))
    export_step(Compound(children=kids, label="standard_band"), os.path.join(HERE, "standard-assembly.step"))
    one = {"skin_contact": metal["contact E1"], "finger_contact": finger, "dock_pin": metal["dock +5V"], "temperature_slug": metal["temp slug"]}
    os.makedirs(os.path.join(HERE, "metal"), exist_ok=True)
    for n, s in one.items(): export_step(s, os.path.join(HERE, "metal", n + ".step"))

    pdf = PdfPages(os.path.join(HERE, "standard-case-and-assembly.pdf"), metadata={"Title": "Standard band: case and assembly", "CreationDate": None})
    def done(f, name): pdf.savefig(f); f.savefig(os.path.join(HERE, name), dpi=170); plt.close(f); print(name)

    # ---- 2 case sizes
    f, ax = sheet(plt, "Standard band: case sizes (mm)", "Drawn 3.4 times real size. For making the parts use the STEP and STL files in case/print; this sheet is for checking them.")
    S = 3.4; body = Compound([shell, cover]); sc = lambda s: s.scale(S)
    v = dict(top=((0, 0, 1), (0, 1, 0), (110, 190)), front=((0, -1, 0), (0, 0, 1), (110, 88)), side=((1, 0, 0), (0, 0, 1), (305, 88)), skin=((0, 0, -1), (0, 1, 0), (305, 190)))
    view(ax, sc(Compound([shell, cover, finger])), *v["top"]); view(ax, sc(body), *v["front"]); view(ax, sc(body), *v["side"])
    view(ax, sc(Compound([shell, cover, win, led, *metal.values()])), *v["skin"])
    for k, t in (("top", "Finger side"), ("front", "Long side"), ("side", "Antenna end"), ("skin", "Skin side")):
        ax.text(v[k][2][0], v[k][2][1] - (52 if k in ("top", "skin") else 16), t, ha="center", fontsize=10, weight="bold")
    q = lambda k, *p: spot([S * c for c in p], *v[k])
    X = P.LUG_X; dim(ax, q("top", -20, 13, 0), q("top", 20, 13, 0), 244, "40.0 body"); dim(ax, q("top", -X, 12, 0), q("top", X, 12, 0), 254, "47.2 with lugs")
    dim(ax, q("top", -20, -13, 0), q("top", -20, 13, 0), 22, "26.0", True)
    ya, yb = q("top", -X, -P.LUG_GAP / 2, 0), q("top", -X, P.LUG_GAP / 2, 0); dim(ax, ya, yb, 13, "20.2 strap", True, 7)
    dim(ax, q("front", -20, 0, 0), q("front", -20, 0, P.H), 22, f"{P.H:.1f}", True); dim(ax, q("front", 20, 0, 1), q("front", 20, 0, 5), 200, "lug 4.0", True, 7)
    dim(ax, q("front", -P.LUG_PIN_X, 0, 1), q("front", P.LUG_PIN_X, 0, 1), 60, f"{2 * P.LUG_PIN_X:.1f} between strap pins"); dim(ax, q("side", 0, -13, 11), q("side", 0, 13, 11), 129, "26.0")
    note(ax, q("top", -8, 0, 11), (62, 266), "finger contact, hole 3.2", 7.5); note(ax, q("top", 14, 11, 11), (168, 266), f"corner radius {P.R_OUT}, top edge {P.FIL_TOP}", 7.5)
    for p, t, xy in (((0, 0, 0), "window 12 x 10\nLEDs in the middle box", (372, 262)), ((-12.1, 6.8, 0), "skin contacts, 5.4 dia.\n24.2 / 13.6 (see table)", (374, 246)), ((0, 8, 0), "temperature slug, 3.0 dia.", (262, 262)),
                     ((9.5, 1.25, 0), "dock pins, 1.1 dia.", (222, 252)), ((-17.4, 10.4, 0), "M1.4 screw", (374, 134))):
        if p == (-12.1, 6.8, 0): t = "skin contacts, 5.4 dia."
        note(ax, q("skin", *p), xy, t, 7.5)
    rows = [("Centre positions, from the middle of the body", "X", "Y")] + [("skin contact E1", -12.1, 6.8), ("skin contact E3", -12.1, -6.8), ("temperature slug", *P.TEMP_C)] + [(k + " pin", *xy) for k, xy in P.DOCK_PINS.items()] + [("finger contact (finger side)", *P.TOP_CONTACT), ("motor", *P.MOTOR_C), ("screws", "-17.4", "+/-10.4")]
    for i, (a, b, c) in enumerate(rows):
        for t, x, h in ((a, 14, "left"), (str(b), 108, "right"), (str(c), 126, "right")): ax.text(x, 50 - 4.6 * i, t, fontsize=7.5, ha=h, weight="bold" if i == 0 else "normal")
    ax.text(150, 50, "Height, skin to finger side", fontsize=7.5, weight="bold")
    for i, (a, b) in enumerate((("bottom cover", "0 - 1.0"), ("skin-side parts", "1.0 - 1.7"), ("circuit board", "1.7 - 2.5"), ("battery-side parts", "2.5 - 4.5"), ("battery", "4.5 - 9.8"), ("room for swelling", "9.8 - 10.1"), ("top wall", "10.1 - 11.1"))):
        ax.text(150, 45.4 - 4.6 * i, a, fontsize=7.5); ax.text(212, 45.4 - 4.6 * i, b, fontsize=7.5, ha="right")
    ax.text(240, 50, "Material: opaque resin (shell, cover); clear resin (windows). X runs along the strap, positive to the\nantenna end; Y as seen from the finger side. Print a test piece before the final parts.", fontsize=7.5, va="top")
    done(f, "standard-case-sizes.png")

    # ---- 3 metal parts
    f, ax = sheet(plt, "Standard band: metal parts to have turned (mm)", "Drawn 14 times real size, side view and end view. Holes in the printed case are 0.1 mm larger. 3D files: cad/metal/. Tolerance +/-0.05 unless noted.")
    S = 14
    def turned(cx, title, steps, qty, mat, notes):
        """steps: (diameter, z0, z1) from the bottom"""
        base = 150
        for d_, a, b in steps: ax.add_patch(plt.Rectangle((cx - d_ / 2 * S, base + a * S), d_ * S, (b - a) * S, fc="#e3e6ea", ec="#222", lw=1))
        top = max(b for _, _, b in steps); ax.plot([cx, cx], [base - 4, base + top * S + 4], color="#888", lw=.5, ls="-.")
        ds = sorted(steps, key=lambda s: s[1])
        for i, (d_, a, b) in enumerate(ds):
            y = base - 9 if i == 0 else base + top * S + 9
            dim(ax, (cx - d_ / 2 * S, base + (a if i == 0 else b) * S), (cx + d_ / 2 * S, base + (a if i == 0 else b) * S), y, f"dia. {d_:g}", fs=8.5)
        xl = cx - max(d_ for d_, *_ in steps) / 2 * S
        dim(ax, (cx, base), (cx, base + top * S), xl - 12, f"{top - 0:g}", True, 8.5)
        fl = max(steps); 
        ax.annotate("", (cx + fl[0] / 2 * S + 5, base + fl[1] * S), (cx + fl[0] / 2 * S + 5, base + fl[2] * S), arrowprops=dict(arrowstyle="-", lw=1.4, color="#1a4f8b", shrinkA=0, shrinkB=0))
        ax.text(cx + fl[0] / 2 * S + 7, base + (fl[1] + fl[2]) / 2 * S, f"{fl[2] - fl[1]:g}", fontsize=8.5, color="#1a4f8b", va="center")
        for d_, *_ in steps: ax.add_patch(plt.Circle((cx, 92), d_ / 2 * S, fc="none", ec="#222", lw=1))
        ax.text(cx, 240, title, ha="center", fontsize=11, weight="bold"); ax.text(cx, 233, f"{qty} per band, {mat}", ha="center", fontsize=9)
        ax.text(cx, 44, notes, ha="center", va="top", fontsize=8.5)
    turned(62, "Skin contact (E1, E3)", [(P.BACK_HEAD_D, 0, P.BACK_HEAD_T), (P.BACK_STEM_D, P.BACK_HEAD_T, P.BACK_STEM_TOP)], 2, "316L steel", "Wide head lies on the skin.\nRound its edge smooth, polish.\nGlue under the whole head.")
    h = P.H + .05 - zi
    turned(168, "Finger contact (E2)", [(FC_FL_D, 0, FC_FL_T), (FC_D, FC_FL_T, h)], 1, "316L steel", "Wide end is inside the case;\nsolder the wire at its edge, flat.\nSmall end stands 0.05 proud. Polish it.")
    turned(262, "Dock pin", [(P.PIN_D, 0, P.T_BOT - P.PIN_SEAT), (P.PIN_FL_D, P.T_BOT - P.PIN_SEAT, P.PIN_TOP)], 3, "316L steel", "Thin end is flush with the skin side.\nThe pins must not touch each other.\nOnly 0.39 mm between GND and RESET.")
    turned(352, "Temperature slug", [(P.TEMP_D - .2, 0, P.TEMP_SLUG_TOP - P.TEMP_FLANGE_T), (4.4, P.TEMP_SLUG_TOP - P.TEMP_FLANGE_T, P.TEMP_SLUG_TOP)], 1, "copper, plated", "Thin end is flush with the skin side.\nPlate it (bare copper stains skin).\nThin gap pad between it and U5.")
    print("finger contact height", round(h, 3)); done(f, "standard-metal-parts.png")
    pdf.close()

if __name__ == "__main__":
    main()
