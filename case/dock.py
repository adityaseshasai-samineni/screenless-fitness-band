"""Charging dock for the standard pod (build123d). Same frame as pod.py: the pod sits skin-side down, skin at z = 0,
the dock is below it and round its long sides. The strap leaves at both ends (+-X) and hangs down.
Run: .venv/bin/python dock.py   -> exports/dock_body, dock_lid, dock_gauge (STEP + STL), dock_assembly.step, pictures, checks"""
import os, math
from build123d import *
import pod as P
from pod import box, cyl, vol_int

# ---- spring pins (3 x "P75" test probe, round tip). MEASURE YOURS and change these before printing
PIN_BARREL_D = 1.02      # barrel
PIN_LEN = 16.5           # overall, plunger out
PIN_TIP_D = 1.0
PIN_HOLE = 1.15          # printed hole: open it with a 1.05-1.1 mm drill if tight
PIN_UP = 1.3             # tip above the seat with no pod = how far the pod presses it
PIN_FORCE = 1.0          # N each, at that travel
# ---- fit
GAP = 0.2                # pod to dock, each side
SEAT_RELIEF = 0.6        # the middle of the seat is lower: only the rim of the pod touches
FLOOR = -8.0             # underside of the block that holds the pins
BOT = -20.0              # table
LID_T = 1.6
WALL_Y = 16.0            # half width
END_X = 26.0             # half length at the four legs
MID_X = 20.2             # half length between the legs: the strap hangs here
STRAP_HALF = 10.3        # strap space, half width (20 mm strap)
RIM_Z = 4.5
# ---- clips: two springy arms, PETG or nylon
ARM_W, ARM_T, ARM_ROOT = 10.0, 1.6, -4.5
ARM_TOP = 13.0
# ---- button: 6 x 6 mm push button with wire legs, 7 mm high over all, pressed from the front (-Y)
BTN = (-13.0, -12.5); BTN_BODY = 6.3; BTN_H = 3.6; BTN_HOLE = 3.9; BTN_WALL = 1.5
CABLE_D, CABLE = 4.2, (10.0, -13.5)       # hole in the back wall (+Y)
LEGS = [(sx * 23.4, sy * 13.2) for sx in (1, -1) for sy in (1, -1)]
SCREW_PILOT, SCREW_CLR, SCREW_HEAD = 1.7, 2.3, 4.2   # M2 x 8 self tapping, from below

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "exports")
yb = P.W / 2 + GAP                         # inner face of rim and arms


def plan(z0, z1):
    """H-shaped outline: open between the legs for the strap"""
    s = box(-END_X, END_X, -WALL_Y, WALL_Y, z0, z1)
    s = fillet(s.edges().filter_by(Axis.Z), 3.0)
    for sx in (1, -1):
        x0, x1 = sorted((sx * MID_X, sx * (END_X + 1)))
        s = s - box(x0, x1, -STRAP_HALF, STRAP_HALF, z0 - 1, z1 + 1)
    return s


def prism_x(pts, x0, x1):
    """(y, z) polygon pulled along x"""
    f = make_face(Polyline(*[Vector(x0, y, z) for y, z in pts], close=True))
    return extrude(f, amount=x1 - x0, dir=(1, 0, 0))


def make_body():
    b = plan(BOT + LID_T, 0)
    # below the lugs the legs stay at z 0 .. 0.8; at the lug tips four posts stop the pod along X
    for sx in (1, -1):
        for sy in (1, -1):
            x0, x1 = sorted((sx * (P.LUG_X + GAP), sx * END_X)); y0, y1 = sorted((sy * STRAP_HALF, sy * WALL_Y))
            b = b + (box(x0, x1, y0, y1, -1, RIM_Z) & plan(-1, RIM_Z))
    # low rims along the long sides
    for sy in (1, -1):
        y0, y1 = sorted((sy * yb, sy * WALL_Y))
        for x0, x1 in ((-14.0, -7.0), (7.0, 14.0)):
            b = b + box(x0, x1, y0, y1, -1, RIM_Z)
    # seat: middle lowered, but not round the pins' guide holes (skin pins are flush, so nothing touches there either)
    b = b - box(-18.0, 18.0, -10.6, 10.6, -SEAT_RELIEF, 1)
    # wiring space, open at the bottom
    b = b - box(-17.5, 15.5, -9.0, 9.0, BOT, FLOOR)
    # clips: slots free the arm down to ARM_ROOT, the arm itself, the hook
    h = ARM_W / 2
    for sy in (1, -1):
        def Y(a, c): return sorted((sy * a, sy * c))
        b = b - box(-h - 1.2, h + 1.2, *Y(yb - 1.4, WALL_Y + 1), ARM_ROOT, 20)
        b = b + box(-h, h, *Y(yb, yb + ARM_T), ARM_ROOT - 0.1, ARM_TOP)
        # hook: its underside lies at 45 deg on the pod's rounded top edge
        cy, cz, r = P.W / 2 - P.FIL_TOP, P.H - P.FIL_TOP, P.FIL_TOP + 0.05
        ty, tz = cy + r / math.sqrt(2), cz + r / math.sqrt(2)      # contact point
        reach = 0.35                                              # hook goes on this far past it
        tip = (ty - reach, tz + reach)
        pts = [(yb + 0.1, tz - (yb + 0.1 - ty)), tip, (tip[0], tip[1] + 0.3), (yb + 0.1, tip[1] + 0.3 + (yb + 0.1 - tip[0]) * 1.2)]
        b = b + prism_x([(sy * a, z) for a, z in pts], -h, h)
    # pins, right through
    for x, y in P.DOCK_PINS.values():
        b = b - cyl(x, y, PIN_HOLE, FLOOR - 1, 1)
    # button in the front wall: body pushed in from the wiring space, stem through the wall
    bx, bz = BTN
    y_front = -WALL_Y + BTN_WALL
    b = b - box(bx - BTN_BODY / 2, bx + BTN_BODY / 2, y_front, -8.9, bz - BTN_BODY / 2, bz + BTN_BODY / 2)
    b = b - Pos(bx, -WALL_Y, bz) * Rot(X=90) * Cylinder(BTN_HOLE / 2, 8)
    # cable
    b = b - Pos(CABLE[0], WALL_Y - 4, CABLE[1]) * Rot(X=90) * Cylinder(CABLE_D / 2, 10)
    # lid screws
    for x, y in LEGS:
        b = b - cyl(x, y, SCREW_PILOT, BOT, BOT + LID_T + 7.5)
    # key rib under the notched lug
    ky = (P.LUG_GAP / 2 + 0.3, P.LUG_GAP / 2 + P.LUG_T - 0.1)
    b = b + box(P.KEY_X[0] + 0.2, P.KEY_X[1] - 0.2, *ky, -1, P.KEY_TOP - 0.2)
    return b


def make_lid():
    l = plan(BOT, BOT + LID_T)
    l = l + (box(-17.2, 15.2, -8.7, 8.7, BOT + LID_T - 0.1, BOT + LID_T + 1.2) - box(-15.7, 13.7, -7.2, 7.2, BOT + LID_T, BOT + LID_T + 2))
    for x, y in LEGS:
        l = l - cyl(x, y, SCREW_CLR, BOT - 1, BOT + 5) - cyl(x, y, SCREW_HEAD, BOT - 1, BOT + 0.8)
    return l


def make_gauge():
    """lies on the seat rim while the pin glue sets: the tips push up into its recess, PIN_UP deep"""
    g = box(-17.0, 17.0, -12.8, 12.8, 0, 4)
    g = g - box(6.5, 12.0, -5.5, 3.5, -1, PIN_UP)
    return g


def pins():
    """pin bodies as fitted, plunger pressed level by the pod; second dict: free, tip PIN_UP above"""
    seated = {k: cyl(x, y, PIN_BARREL_D, PIN_UP - PIN_LEN, 0) for k, (x, y) in P.DOCK_PINS.items()}
    free = {k: cyl(x, y, PIN_TIP_D, -1, PIN_UP) for k, (x, y) in P.DOCK_PINS.items()}
    return seated, free


def main():
    bad = []
    def check(ok, text):
        print(("ok   " if ok else "BAD  ") + text)
        if not ok:
            bad.append(text)
    os.makedirs(OUT, exist_ok=True)
    body, lid, gauge = make_body(), make_lid(), make_gauge()
    shell, cover = P.make_shell(), P.make_cover()
    podm = P.metal()
    for n, s in (("dock_body", body), ("dock_lid", lid), ("dock_gauge", gauge)):
        check(len(s.solids()) == 1 and s.is_valid, f"{n}: one sound piece, {s.volume / 1000:.1f} cm3")
        export_step(s, f"{OUT}/{n}.step"); export_stl(s, f"{OUT}/{n}.stl", tolerance=0.02, angular_tolerance=0.2)
    bb = Compound([body, lid]).bounding_box()
    print(f"     dock {bb.size.X:.1f} x {bb.size.Y:.1f} x {bb.size.Z:.1f} mm")
    pod = [("shell", shell), ("cover", cover)] + list(podm.items())
    # 1 seated
    for n, s in pod[:2]:
        check(vol_int(s, body) < 0.002, f"pod {n} seated: overlap {vol_int(s, body):.3f} mm3")
    drop = [Pos(0, 0, -0.05) * s for _, s in pod[:2]]
    check(sum(vol_int(s, body) for s in drop) > 0.3, "the pod really rests on the seat")
    # 2 straight way down, arms bent away
    h = ARM_W / 2 + 0.01
    noarms = body - box(-h, h, yb - 1, WALL_Y, ARM_ROOT, 20) - box(-h, h, -WALL_Y, -yb + 1, ARM_ROOT, 20)
    check(max(vol_int(Pos(0, 0, z) * s, noarms) for z in (0.5, 1, 2, 4, 8, 12) for _, s in pod[:2]) < 0.002, "nothing in the way going down (arms bent out)")
    # 3 held: a small lift must meet the hooks; side play
    lift = vol_int(Pos(0, 0, 0.3) * shell, body); check(lift > 0.05, f"lifted 0.3 mm the hooks hold it (overlap {lift:.2f} mm3)")
    for dx, dy in ((0.35, 0), (-0.35, 0), (0, 0.35), (0, -0.35)):
        check(vol_int(Pos(dx, dy, 0) * shell, body) + vol_int(Pos(dx, dy, 0) * cover, body) > 0.01, f"stopped within 0.35 mm at {dx:+}, {dy:+}")
    # 4 turned round
    r = Rot(Z=180)
    v = vol_int(r * shell, body); check(v > 0.5, f"turned round it hits the key ({v:.2f} mm3)")
    z = next(z / 20 for z in range(0, 80) if vol_int(Pos(0, 0, z / 20) * (r * shell), noarms) < 0.002)
    seated, free = pins()
    print(f"     turned round it stands {z:.2f} mm too high there")
    touch = [(k, m) for k, p in free.items() for m, s in podm.items() if vol_int(Pos(0, 0, 0) * (r * s), p) > 0]
    check(not touch, f"turned round, the pins touch no metal {touch}")
    # 5 each pin on its own contact and no other, at the worst sideways play
    names = list(P.DOCK_PINS)
    for k in names:
        x, y = P.DOCK_PINS[k]
        d = min(math.hypot(x - P.DOCK_PINS[o][0], y - P.DOCK_PINS[o][1]) for o in names if o != k)
        worst = math.hypot(GAP, GAP) + 0.10 + 0.15                 # play, pin wobble (guess), print error (guess)
        check(worst < P.PIN_D / 2 and d - P.PIN_D / 2 - PIN_TIP_D / 2 > worst, f"{k}: tip up to {worst:.2f} mm off centre, contact radius {P.PIN_D / 2:.2f}, "
              f"next contact {d - P.PIN_D / 2 - PIN_TIP_D / 2:.2f} mm from the tip")
        check(vol_int(seated[k], body) < 0.001, f"{k}: barrel hole clear; sticks {-(PIN_UP - PIN_LEN) + FLOOR:.1f} mm into the wiring space")
    check(PIN_UP - PIN_LEN > BOT + LID_T + 2, f"pin tails end {PIN_UP - PIN_LEN - BOT - LID_T:.1f} mm above the lid")
    # 6 strap
    for sx in (1, -1):
        x0, x1 = sorted((sx * 20.6, sx * 23.8)); st = box(x0, x1, -10, 10, BOT, 6)
        check(vol_int(st, body) + vol_int(st, lid) < 0.001, f"strap hangs free at {'+' if sx > 0 else '-'}X")
    # 7 clip strength, simple cantilever
    E, L = 2000.0, P.H - ARM_ROOT; I = ARM_W * ARM_T ** 3 / 12
    ty = P.W / 2 - P.FIL_TOP + (P.FIL_TOP + .05) / math.sqrt(2)
    bend = P.W / 2 - (ty - 0.35); k = 3 * E * I / L ** 3; strain = 1.5 * ARM_T * bend / L ** 2
    lift = 3 * PIN_FORCE / (2 * k)
    print(f"     clip bends {bend:.2f} mm, {k * bend:.1f} N per arm, strain {100 * strain:.1f} % (E 2 GPa); pins push {3 * PIN_FORCE:.1f} N and lift the pod {lift:.2f} mm")
    check(strain < 0.015 and lift < 0.35 * .9 and PIN_UP - lift > 0.7, "clips hold against the pins without overstrain")
    # 8 button and lid
    check(vol_int(lid, body) < 0.001, "lid fits")
    btn = box(BTN[0] - 3, BTN[0] + 3, -WALL_Y + BTN_WALL, -WALL_Y + BTN_WALL + BTN_H, BTN[1] - 3, BTN[1] + 3)
    check(vol_int(btn, body) < 0.001, "button body fits")
    print("RESULT: " + ("all checks passed" if not bad else f"{len(bad)} PROBLEMS: " + "; ".join(bad)))
    asm = Compound(children=[body, lid, shell, cover] + list(podm.values()) + list(seated.values()))
    export_step(asm, f"{OUT}/dock_assembly.step")
    pictures(body, lid, gauge, shell, cover, podm, seated, btn)
    return bad


def pictures(body, lid, gauge, shell, cover, podm, seated, btn):
    import numpy as np, matplotlib; matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    def tris(s, off):
        v, t = s.tessellate(0.08, 0.3); v = np.array([(p.X, p.Y, p.Z) for p in v]) + np.array(off); return v[np.array(t)]
    def panel(ax, items, elev, azim, title):
        T, C = [], []
        for s, c, o in items:
            t = tris(s, o); n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]); n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
            sh = 0.5 + 0.5 * np.clip(np.abs(n @ np.array([.35, -.5, .8])), 0, 1)
            T.append(t); C.append(np.array(matplotlib.colors.to_rgb(c))[None] * sh[:, None])
        ax.add_collection3d(Poly3DCollection(np.concatenate(T), facecolors=np.concatenate(C), edgecolors="none"))
        ax.set_xlim(-27, 27); ax.set_ylim(-27, 27); ax.set_zlim(-24, 30); ax.set_box_aspect((1, 1, 1), zoom=1.45)
        ax.view_init(elev, azim); ax.set_axis_off(); ax.set_title(title)
    D, L_, S, M = "#7a8794", "#56616c", "#4a7fb5", "#d4a017"
    free = [(Pos(0, 0, PIN_UP) * (s & box(-30, 30, -30, 30, -3, 1)), M, (0, 0, 0)) for s in seated.values()]
    fig = plt.figure(figsize=(14, 11))
    panel(fig.add_subplot(221, projection="3d"), [(body, D, (0, 0, 0)), (lid, L_, (0, 0, 0))] + free, 38, -60, "Dock, empty: three spring pins, two clips")
    panel(fig.add_subplot(222, projection="3d"), [(body, D, (0, 0, 0)), (lid, L_, (0, 0, 0)), (shell, S, (0, 0, 0)), (cover, "#c0643c", (0, 0, 0))], 28, -60, "Band clicked in (strap not drawn)")
    panel(fig.add_subplot(223, projection="3d"), [(body, D, (0, 0, 0)), (btn, "#222222", (0, 0, 0))] + [(s, M, (0, 0, 0)) for s in seated.values()], -50, -60, "From below, lid off")
    ax = fig.add_subplot(224); y = P.DOCK_PINS["dock +5V"][0]
    slab = box(y - .01, y + .01, -40, 40, -40, 40); a2 = box(-.01, .01, -40, 40, -40, 40)
    for s, c in [(body, D), (lid, L_), (shell, S), (cover, "#c0643c")] + [(m, "#999999") for m in podm.values()] + [(m, M) for m in seated.values()]:
        for off, sl, x in ((-20, a2, 0), (20, slab, y)):
            q = s & sl
            for so in (q.solids() if q else []):
                for f in so.faces().filter_by(Axis.X):
                    if abs(f.center().X - (x - .01)) > 1e-3: continue
                    v, t = f.tessellate(.02, .3)
                    for tr in t: ax.fill([v[i].Y + off for i in tr], [v[i].Z for i in tr], color=c, lw=0)
    ax.set_aspect("equal"); ax.set_title("Cut through the clips (left) and the +5 V and GND pins (right)"); ax.set_xlim(-38, 38)
    fig.tight_layout(); fig.savefig(f"{OUT}/view_dock.png", dpi=110); plt.close(fig)


if __name__ == "__main__":
    raise SystemExit(bool(main()))
