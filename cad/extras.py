"""What the case files leave out: the Air's clear resin and slot epoxy, and both docks with their spring pins, button and cable.
The fills and the standard dock follow the design notes. The Air's pin tips (0.6 mm) are an assumption: no exact pin is chosen yet."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); CASE = os.path.join(HERE, "..", "case"); sys.path[:0] = [p for p in (CASE, HERE) if p not in sys.path]
from build123d import *
WALL = .8
APERT = {"LED": (-2.75, -.45, -2.15, 2.15), "PD12": (-7.5, -5.5, -3.35, 3.35), "PD34": (1.35, 3.35, -3.35, 3.35)}   # as in case/air/shell.py
SLOTS = {"E1": (-11.8, -4.4, -2.8), "E3": (5.2, -4.6, -3.5)}
AIR_POGO = {"+5 V": (.35, 0.), "GND": (3.65, 0.), "RESET": (-1.9, 0.)}
STEPS = os.path.join(CASE, "air", "exports")
def bx(x0, x1, y0, y1, z0, z1): return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)
def one(s): return s if isinstance(s, Compound) else Compound(s.solids()) if hasattr(s, "solids") else Compound(list(s))
def air_fills(P):
    """P: parts by name. returns clear resin and epoxy bodies"""
    full = import_step(os.path.join(STEPS, "snap_dummy.step")); resin = {k: one(bx(*v, 0, WALL) & full) for k, v in APERT.items()}
    resin["status"] = one((Pos(-6.9, 5.3, 7) * Cylinder(.6, 5) & full) - Pos(0, 0, -WALL) * full - P["shell_top"])
    epoxy = {k: one(bx(sx - .8, sx + .8, sy - .3, y0 + .05, 0, .2) + bx(sx - .8, sx + .8, sy - .3, sy + .3, 0, WALL) - P["contact_" + k] - P["shell_bottom"] & full) for k, (sx, sy, y0) in SLOTS.items()}
    return resin, epoxy
def air_dock():
    """in the frame of the pod (dock above it, upside down); pins as they stand with no pod"""
    d = import_step(os.path.join(STEPS, "dock.step")); pins = {k: Pos(x, y, 11.8) * Cylinder(.45, 6.4) + Pos(x, y, 8.1) * Cylinder(.3, 1.2) for k, (x, y) in AIR_POGO.items()}
    return d, pins
def std_dock():
    import dock as D
    _, free = D.pins(); seated = D.pins()[0]; pins = {k.replace("dock ", "").replace("+5V", "+5 V"): Pos(0, 0, 0) * (free[k] + Pos(0, 0, -1) * seated[k]) for k in free}
    x, z = D.BTN; b = D.BTN_BODY - .3; y = -D.WALL_Y + D.BTN_WALL
    btn = bx(x - b / 2, x + b / 2, y, y + D.BTN_H, z - b / 2, z + b / 2) + Pos(x, y - 1.7, z) * Rot(X=90) * Cylinder(1.75, 3.4)
    cx, cz = D.CABLE; cable = Pos(cx, D.WALL_Y + 8, cz) * Rot(X=90) * Cylinder(1.9, 26)
    return dict(body=D.make_body(), lid=D.make_lid(), pins=pins, button=btn, cable=cable)
