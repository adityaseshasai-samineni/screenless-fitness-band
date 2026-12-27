"""3D fit check: clearance of every body to the 0.8 mm wall and to the other bodies.
run: ../.venv/bin/python fit.py [gap]     gap = design gap between module (with solder) and floor"""
import sys
import numpy as np
import geom as G, parts as P

WALL = G.WALL


def offboard(zp0, cell_t=P.CELL_T, swell=P.SWELL):
    zp1 = zp0 + P.PCB_T
    zb = zp1 + P.TOPH + P.INSUL
    out = {}
    out['motor'] = (G.cyl_surface(G.MOTOR_X, 0, P.MOTOR_R, zp0 - 0.7, zp0 - 0.7 + P.MOTOR_T),
                    (G.MOTOR_X - P.MOTOR_R, G.MOTOR_X + P.MOTOR_R, -P.MOTOR_R, P.MOTOR_R, zp0 - 0.7, zp0 - 0.7 + P.MOTOR_T))
    x0 = P.CELL_X1 - P.CELL_L
    out['cell+PCM'] = (G.pouch_surface(x0, P.CELL_X1, P.CELL_W / 2, zb, zb + cell_t, P.CELL_PINCH), (x0, P.CELL_X1, -5, 5, zb, zb + cell_t))
    b = (x0 + 0.2 * P.CELL_L, x0 + 0.8 * P.CELL_L, -3, 3, zb + cell_t, zb + cell_t + swell)
    out['cell swell'] = (G.box_surface(b), b)
    out['PCB'] = (None, None)
    return out


def pcb_surface(zp0):
    hl, hw, r = (G.PCB_X1 - G.PCB_X0) / 2, G.PCB_HW, G.PCB_R
    cx = (G.PCB_X0 + G.PCB_X1) / 2
    s, c = hl - r, hw - r
    pts = [(cx + sx * (s + r * np.cos(t)), sy * (c + r * np.sin(t))) for sx in (1, -1) for sy in (1, -1) for t in np.linspace(0, np.pi / 2, 60)]
    pts += [(x, sy * hw) for x in np.linspace(cx - s, cx + s, 100) for sy in (1, -1)]
    pts += [(cx + sx * hl, y) for y in np.linspace(-c, c, 30) for sx in (1, -1)]
    return np.array([(x, y, z) for x, y in pts for z in (zp0, zp0 + P.PCB_T)])


def run(gap, verbose=False, cell_t=P.CELL_T, swell=P.SWELL):
    zp0 = WALL + gap + P.SOLDER + P.MOD_H
    res = {}
    for k, (side, b) in P.bodies(zp0).items():
        res[k] = G.depth(G.box_surface(b, 0.15)).min() - WALL
    off = offboard(zp0, cell_t, swell)
    for k, (pts, b) in off.items():
        res[k] = G.depth(pts if pts is not None else pcb_surface(zp0)).min() - WALL
    return zp0, res, off


def gaps_between(zp0, off):
    """clearances between bodies that can collide"""
    bodies = P.bodies(zp0)
    zp1 = zp0 + P.PCB_T
    out = {}
    cell = off['cell+PCM'][1]
    under = [(b[5], k) for k, (s, b) in bodies.items() if s == 't' and b[0] < cell[1] and b[1] > cell[0] and b[2] < cell[3] and b[3] > cell[2]]
    top = max(under)
    out['cell (insulator) - tallest part under it (%s)' % top[1]] = cell[4] - P.INSUL - top[0]
    out['cell - motor'] = cell[4] - off['motor'][1][5]
    out['motor - PCB cut-out (radial)'] = 3.65 - P.MOTOR_R
    near = []
    for k, (s, b) in bodies.items():
        if s == 's' or b[4] < off['motor'][1][5]:
            dx = max(b[0] - G.MOTOR_X, G.MOTOR_X - b[1], 0); dy = max(b[2], -b[3], 0)
            near.append((np.hypot(dx, dy) - P.MOTOR_R, k))
    out['motor - nearest board part (%s), in plan' % min(near)[1]] = min(near)[0]
    for k, c in P.TOP_CONTACTS.items():
        X, Y = np.meshgrid(np.linspace(c[0], c[1], 8), np.linspace(c[2], c[3], 8))
        zs = np.arange(5.0, 8.3, 0.01)
        ins = []
        for x, y in zip(X.ravel(), Y.ravel()):
            d = G.depth(np.c_[np.full(zs.size, x), np.full(zs.size, y), zs]) - WALL
            ins.append(zs[d >= 0].max())
        x_in = min(ins)
        under_top = off['cell swell'][1][5] if (c[0] < off['cell swell'][1][1] and c[1] > off['cell swell'][1][0]) else off['cell+PCM'][1][5]
        out['inner face at contact %s - cell top (space for tab + wire)' % k] = x_in - under_top
    return out


# worst-case stack-up, all in the unfavourable direction (mm)
TOL = {'module height (DS2454)': 0.03, 'solder standoff': 0.05, 'PCB support / resin print': 0.10, 'board bow over the part': 0.05}
CELL_TOL = {'length': 0.5, 'width': 0.2, 'thickness': 0.2}     # usual pouch tolerances (assumed, ask the seller)

if __name__ == '__main__':
    gap = float(sys.argv[1]) if len(sys.argv) > 1 else 0.10
    zp0, res, off = run(gap)
    bodies = P.bodies(zp0)
    print('design gap under the module %.2f mm, PCB skin face z = %.2f, cell %g x %g x %g' % (gap, zp0, P.CELL_T, P.CELL_W, P.CELL_L))
    print('\nminimum clearance to the 0.8 mm wall surface (negative = needs the wall thinned by that much)')
    for k, v in sorted(res.items(), key=lambda kv: kv[1]):
        side = {'s': 'skin', 't': 'battery', None: '-'}[bodies.get(k, (None,))[0]]
        print('  %-12s %-8s %-34s %+5.2f' % (k, side, P.B.get(k, {}).get('value', '')[:34], v))
    print('\nbetween bodies')
    for k, v in gaps_between(zp0, off).items():
        print('  %-62s %+5.2f' % (k, v))
    wc = sum(TOL.values())
    print('\nskin side worst case: %s = %.2f mm' % (' + '.join('%s %.2f' % kv for kv in TOL.items()), wc))
    for k in ('U1', 'C13', 'C14', 'L1', 'C5'):
        print('  %-4s nominal %+.2f -> worst %+.2f (before the 0.10 wall relief)' % (k, res[k], res[k] - wc))
    P.CELL_L += CELL_TOL['length']; P.CELL_W += CELL_TOL['width']
    _, r2, _ = run(gap, cell_t=P.CELL_T + CELL_TOL['thickness'])
    print('cell at +%s (tolerances assumed): corner clearance %+.2f, swell room left %+.2f' % (CELL_TOL, r2['cell+PCM'], r2['cell swell']))
