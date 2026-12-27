"""Case, snap dummy, dock and assembly (STEP + STL). Personal use, no third-party branding.
run: ../.venv/bin/python shell.py"""
import os
import numpy as np
from build123d import *
import geom as G, parts as P

H = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(H, 'exports')
WALL = G.WALL
GAP = 0.10                                  # design gap under the module (see fit.py)
ZP0 = WALL + GAP + P.SOLDER + P.MOD_H       # PCB skin face
SPLIT, LAP = 2.3, 0.5                       # glue joint plane (widest section) and lap height
ZS = list(G._z)


def loft_sections(secs):
    faces = []
    for z, L, W, r in secs:
        faces.append(Plane.XY.offset(z) * RectangleRounded(2 * L, 2 * W, min(r, W - 0.05, L - 0.05)))
    return loft(faces, ruled=True)


def crown_solid(drop):
    xs = np.linspace(-19, 19, 80)
    pts = [(x, 0, float(G.crown(x)) - drop) for x in xs]
    pts += [(19, 0, -2), (-19, 0, -2)]
    face = make_face(Polyline(*[Vector(*p) for p in pts], close=True))
    return extrude(face, amount=12, both=True, dir=(0, 1, 0))


def outer():
    secs = [(z, L, W, G.R_FRAC * W) for z, L, W in zip(G._z, G._L, G._W)]
    return loft_sections(secs) & crown_solid(0)


def offset_section(z, t):
    """plan pill of the surface lying t inside the outer skin at height z"""
    def reach(ax):
        lo, hi = 0.0, 18.0
        for _ in range(30):
            m = (lo + hi) / 2
            p = [m, 0, z] if ax == 0 else [0, m, z]
            lo, hi = (m, hi) if G.depth(np.array([p]))[0] >= t else (lo, m)
        return lo
    L, W = reach(0), reach(1)
    Wo = float(np.interp(z, G._z, G._W))
    return z, L, W, max(0.5, G.R_FRAC * Wo - (Wo - W))


def inner(t):
    """solid bounded by the surface t inside the outer skin (top face = crown lowered by t)"""
    secs = [offset_section(float(z), t) for z in [t] + list(np.arange(t + 0.25, 8.3 - t - 0.05, 0.25)) + [8.3 - t - 0.04]]
    secs.append((8.6,) + secs[-1][1:])          # extruded upwards, then cut by the lowered crown
    return loft_sections(secs) & crown_solid(t)


def bx(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)


print('building outer / inner ...')
OUTER = outer()
CAV = inner(WALL)
MID = inner(0.40)
# dock key: 0.5 mm notch in the antenna-end wall (inside of the outline; 0.6 mm of extra resin behind it)
NOTCH = bx(17.45 - 0.50, 19, -1.5, 1.5, 1.2, 3.0)
boss = bx(15.6, 19, -2.0, 2.0, 0.8, 2.99) & inner(WALL)          # backing inside the cavity
CAV = CAV - bx(16.05, 19, -2.0, 2.0, 0.8, 2.99)
OUTER_N = OUTER - NOTCH

# ---- local wall reliefs where a body comes closer than 0.05 mm (fit.py)
bodies = P.bodies(ZP0)
relief = []
for k, (s, b) in bodies.items():
    d = G.depth(G.box_surface(b, 0.15)).min() - WALL
    if d < 0.05:
        r = bx(b[0] - 0.15, b[1] + 0.15, b[2] - 0.15, b[3] + 0.15, b[4] - 0.10, b[5] + 0.1)
        relief.append((k, round(float(WALL + d - 0.10), 2)))
        CAV = CAV + (r & MID)
print('wall reliefs (part, local wall mm):', relief)

SHELL = OUTER_N - CAV
# ---- optical apertures (filled with clear UV resin), LED / photodiode barrier ring
APERT = {'LED': (-2.75, -0.45, -2.15, 2.15), 'PD12': (-7.5, -5.5, -3.35, 3.35), 'PD34': (1.35, 3.35, -3.35, 3.35)}
for x0, x1, y0, y1 in APERT.values():
    SHELL -= bx(x0, x1, y0, y1, -1, WALL + 0.01)
ring = bx(-3.1, -0.1, -2.55, 2.55, WALL - 0.02, ZP0 - 0.15) - bx(-2.75, -0.45, -2.15, 2.15, 0, 5)
SHELL += ring
# ---- PCB rest pads (skin side of the board; positions clear of all parts)
REST = [(-4.7, 4.5), (-4.7, -2.8), (2.9, -4.5), (0.6, 2.6)]
for x, y in REST:
    SHELL += Pos(x, y, (WALL - 0.02 + ZP0) / 2) * Cylinder(0.45, ZP0 - WALL + 0.02)
# ---- skin electrodes: 0.2 mm 316L plates in 0.2 recesses, tab through a slot
SLOTS = {'E1': (-11.8, -4.4), 'E3': (5.2, -4.6)}
for k, (x0, x1, y0, y1) in P.SKIN_CONTACTS.items():
    sx, sy = SLOTS[k]
    SHELL -= bx(x0, x1, y0, y1, -1, 0.2)
    SHELL -= bx(sx - 0.8, sx + 0.8, sy - 0.3, y0 + 0.05, -1, 0.2)      # groove for the tab
    SHELL -= bx(sx - 0.8, sx + 0.8, sy - 0.3, sy + 0.3, -1, WALL + 0.3)
# ---- metal path to the TMP117 (U5): hole 0.05 larger than the rod all round, glued with black epoxy
sx, sy = P.SLUG_XY
SHELL -= Pos(sx, sy, WALL / 2) * Cylinder(P.SLUG_D / 2 + 0.05, WALL + 0.2)
u5 = bodies['U5'][1]
print('slug under U5: covers x %.2f..%.2f of the body %.2f..%.2f; floor left to the photodiode opening %.2f, to the LED ring %.2f; putty gap %.2f mm' % (
    sx - P.SLUG_D / 2, sx + P.SLUG_D / 2, u5[0], u5[1], sx - P.SLUG_D / 2 - 0.05 - APERT['PD12'][1], -3.1 - (sx + P.SLUG_D / 2 + 0.05), u5[4] - WALL))
assert u5[0] < sx - P.SLUG_D / 2 and sx + P.SLUG_D / 2 < u5[1]
# ---- top contacts: recess (0.3 plate, reset 0.5 deep) + tab slot
for k, (x0, x1, y0, y1) in P.TOP_CONTACTS.items():
    depth = 0.5 if k == 'RST' else 0.3
    SHELL -= bx(x0, x1, y0, y1, 5, 10) - crown_solid(depth)
    cx = (x0 + x1) / 2
    SHELL -= bx(cx - 0.25, cx + 0.25, -0.6 if k == 'RST' else -0.75, 0.6 if k == 'RST' else 0.75, 5.5, 10)
SHELL -= Pos(-6.9, 5.3, 7) * Cylinder(0.6, 5) & (SHELL - bx(-20, 20, -10, 10, 0, 5))   # status LED window

# ---- split with a vertical lap inside the wall (bottom keeps the outer part, top a tongue)
_, L4, W4, r4 = offset_section(SPLIT + LAP, 0.40)


def prism(d, z0, z1):
    return Pos(0, 0, z0) * extrude(RectangleRounded(2 * (L4 + d), 2 * (W4 + d), r4 + d), z1 - z0)


lapz = SHELL & bx(-20, 20, -10, 10, SPLIT, SPLIT + LAP)
bottom = (SHELL & bx(-20, 20, -10, 10, -1, SPLIT)) + (lapz - prism(0.05, SPLIT - 1, SPLIT + 2))
top = (SHELL & bx(-20, 20, -10, 10, SPLIT, 10)) - (bx(-20, 20, -10, 10, SPLIT, SPLIT + LAP + 0.1) - prism(-0.05, SPLIT - 1, SPLIT + 2))


def biggest(s, name):
    sols = sorted(s.solids(), key=lambda q: -q.volume)
    print('%-12s solids %d, volume %.0f mm3, others %s, bbox %s' % (name, len(sols), sols[0].volume,
          [round(q.volume, 2) for q in sols[1:6]], sols[0].bounding_box()))
    return sols[0]


def save(s, name):
    export_step(s, os.path.join(OUT, name + '.step'))
    export_stl(s, os.path.join(OUT, name + '.stl'), tolerance=0.02, angular_tolerance=0.2)


bottom, top = biggest(bottom, 'shell_bottom'), biggest(top, 'shell_top')
save(bottom, 'shell_bottom')
save(top, 'shell_top')
dummy = biggest(OUTER_N, 'snap_dummy')
save(dummy, 'snap_dummy')

# ---- contact plates (316L sheet cutting templates)
plates = []
for k, (x0, x1, y0, y1) in P.SKIN_CONTACTS.items():
    plates.append((k, bx(x0 + 0.05, x1 - 0.05, y0 + 0.05, y1 - 0.05, 0, 0.2)))
for k, (x0, x1, y0, y1) in P.TOP_CONTACTS.items():
    depth, t = (0.5, 0.2) if k == 'RST' else (0.3, 0.3)
    plates.append((k, bx(x0 + .05, x1 - .05, y0 + .05, y1 - .05, 5, 10) & (crown_solid(depth - t) - crown_solid(depth))))

# ---- dock: pebble upside down, pogo pins from below, snap ridges into the waist
base_z = 8.3
env_z = np.arange(1.5, 8.55, 0.1)
W_env = [max(np.interp(np.arange(min(z, 8.3), 8.35, 0.05), G._z, G._W)) + 0.15 for z in env_z[:-1]]
L_env = [max(np.interp(np.arange(min(z, 8.3), 8.35, 0.05), G._z, G._L)) + 0.15 for z in env_z[:-1]]
nest = loft_sections([(float(z), float(L), float(W), G.R_FRAC * float(W)) for z, L, W in zip(env_z[:-1], L_env, W_env)])
nest = nest & (Pos(0, 0, 0.0) * crown_solid(-0.05))
body = bx(-20, 20, -10.0, 10.0, 1.5, 8.3 + 7.0)
dock = body - nest
for x in (-7.0, 7.0):                                  # waist ridges on flexing side walls
    for sgn in (-1, 1):
        ww = float(np.interp(4.8, G._z, G._W))
        y_in = ww + 0.02
        ridge = bx(x - 3, x + 3, min(sgn * y_in, sgn * 7.9), max(sgn * y_in, sgn * 7.9), 4.5, 5.1)
        dock += ridge & (body - (OUTER - bx(-20, 20, -10, 10, 0, 0.01)))
        for dx in (-3.6, 3.6):
            dock -= bx(x + dx - 0.4, x + dx + 0.4, min(sgn * 6.0, sgn * 9.0), max(sgn * 6.0, sgn * 9.0), 0, 10.5)
        dock -= bx(x - 3.6, x + 3.6, min(sgn * 8.7, sgn * 9.2), max(sgn * 8.7, sgn * 9.2), 0, 10.5)
dock += bx(17.0, 17.9, -1.3, 1.3, 1.5, 3.0)        # key rib for the notch in the antenna end
POGO = {'VBUS': (0.35, 0.0), 'GND': (3.65, 0.0), 'RST': (-1.9, 0.0)}
for k, (x, y) in POGO.items():
    dock -= Pos(x, y, 11) * Cylinder(0.5, 12)          # 1.0 mm holes: ~0.9 mm pogo barrel, glue in
dock -= bx(-6, 6, -3, 3, 8.3 + 2.0, 8.3 + 7.1)         # wiring space, closed by tape
dock = biggest(dock, 'dock')
save(dock, 'dock')

# ---- assembly
board = import_step(os.path.join(H, '../../air/fab/air.step'))
board = Pos(-130, 100, ZP0) * board               # KiCad point (130, 100) is the middle of the case
kids = [copy for copy in (bottom, top)]
kids[0].label, kids[1].label = 'shell_bottom', 'shell_top'
kids.append(board); board.label = 'routed_board'
have_model = ('C', 'R', 'L', 'TVS', 'D3', 'D4')
for k, (s, b) in bodies.items():
    if k.startswith(('C', 'R', 'L2', 'L1', 'TVS', 'D3', 'D4', 'TP', 'U4')) and not k.startswith('RST'):
        continue
    o = bx(*b); o.label = k; kids.append(o)
m = Pos(G.MOTOR_X, 0, ZP0 - 0.7 + P.MOTOR_T / 2) * Cylinder(P.MOTOR_R, P.MOTOR_T); m.label = 'motor'; kids.append(m)
zb = ZP0 + P.PCB_T + P.TOPH + P.INSUL
L_CELL = P.CELL_L
cell = bx(P.CELL_X1 - L_CELL, P.CELL_X1, -5, 5, zb, zb + P.CELL_T)
cell = chamfer(cell.edges().filter_by(Axis.Z), 1.0)
cell = fillet(cell.faces().sort_by(Axis.Z)[-1].edges(), 0.5); cell.label = 'cell_3x10x20'; kids.append(cell)
slug = Pos(*P.SLUG_XY, WALL / 2) * Cylinder(P.SLUG_D / 2, WALL); slug.label = 'temp_slug'; kids.append(slug)
for k, p in plates:
    p.label = 'contact_' + k; kids.append(p)
export_step(Compound(children=kids, label='air_pebble'), os.path.join(OUT, 'assembly.step'))
# interference volumes (solid check, independent of the point model)
for name, part in (('motor', m), ('cell', cell)):
    v = sum((part & s).volume for s in (bottom, top) if (part & s) is not None)
    print('interference %s vs shell: %.3f mm3' % (name, v))
for k, (s, b) in bodies.items():
    o = bx(*b)
    for sh, nm in ((bottom, 'bottom'), (top, 'top')):
        i = o & sh
        v = 0 if i is None else sum(q.volume for q in i.solids())
        if v > 0.005:
            print('interference %s vs %s: %.3f mm3' % (k, nm, v))

# ---- achieved wall (vertices of the cavity surface against the outer skin)
for nm, t in (('cavity', inner(WALL)),):
    v, _ = t.tessellate(0.02, 0.2)
    d = G.depth(np.array([(p.X, p.Y, p.Z) for p in v]))
    d = d[d > 0.1]
    print('wall of the lofted cavity before reliefs: min %.3f, 1st percentile %.3f' % (d.min(), np.percentile(d, 1)))

# ---- assembly-path and dock checks
def vol(a, b):
    i = a & b
    return 0.0 if i is None else sum(q.volume for q in i.solids())


print('top/bottom overlap %.3f mm3' % vol(top, bottom))
pcb = extrude(Pos(0, 0, ZP0) * (Pos(-1.8, 0) * RectangleRounded(28.8, 14.0, 6.0)), 6)
print('PCB path into bottom shell (straight down): %.3f mm3' % vol(pcb, bottom))
path = bx(P.CELL_X1 - L_CELL, P.CELL_X1, -5, 5, 0.0, zb + P.CELL_T)
print('cell path into top shell (straight up): %.3f mm3' % vol(path, top))
peb = dummy
print('dock vs seated pebble %.2f mm3 (ridges in waist + rib in notch should be ~0)' % vol(peb, dock))
rev = mirror(peb, Plane.YZ)
print('dock vs reversed pebble at the seated position %.2f mm3 (>0 = key blocks it)' % vol(rev, dock))
