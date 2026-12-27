"""Version B mechanical constants; shell model copied from band-mech/air_fit.py (traced Fitbit Air outline, +-0.2 mm)."""
import numpy as np
WALL = 0.8          # printed resin wall (SLA), everywhere
FIT = 0.10          # extra clearance part-to-wall

# ---------------------------------------------------------------- outer profile
_z = [0.0, 0.28, 0.53, 0.78, 1.28, 1.9, 2.3, 3.0, 3.5, 4.0, 4.4, 4.83, 5.3, 6.03, 6.8, 7.3, 7.65, 8.0, 8.3]
_W = [4.5, 5.75, 6.75, 7.4, 8.0, 8.2, 8.25, 8.25, 7.9, 7.3, 6.95, 6.88, 7.05, 7.18, 6.88, 6.25, 5.4, 3.9, 2.5]
_L = [13.5, 14.8, 16.0, 17.1, 17.3, 17.4, 17.45, 17.2, 16.8, 16.4, 16.4, 16.45, 16.7, 16.65, 15.8, 14.6, 13.6, 11.0, 8.0]
R_FRAC = 0.95       # plan-view end radius as a fraction of half-width (pill shape)


def inside_outer(x, y, z, rfrac=None):
    rf = R_FRAC if rfrac is None else rfrac
    if z < 0 or z > 8.3 - 0.85 * (min(abs(x), 16) / 13.3) ** 2:   # top is crowned along x
        return False
    W, L = np.interp(z, _z, _W), np.interp(z, _z, _L)
    r = rf * W
    dx, dy = abs(x) - (L - r), abs(y) - (W - r)
    if dx > r or dy > r:
        return False
    return not (dx > 0 and dy > 0 and dx * dx + dy * dy > r * r)


_d = np.array([(a, b, c) for a in (-1, 0, 1) for b in (-1, 0, 1) for c in (-1, 0, 1) if (a, b, c) != (0, 0, 0)], float)
_d /= np.linalg.norm(_d, axis=1)[:, None]


def in_cavity(p, wall=WALL, rfrac=None):
    """True if every point within `wall` of p is still inside the outer skin."""
    return all(inside_outer(*(np.array(p) + wall * d), rfrac) for d in _d)



OX, OY = 130.0, 100.0
PCB_X0, PCB_X1, PCB_HW, PCB_R = -16.2, 12.6, 7.0, 6.0
KEEP_X = 7.6
MOTOR_X, MOTOR_R = -11.35, 3.65
SKIN_H, PCB_T, TOP_H = 1.00, 0.80, 0.60
Z_PCB0 = WALL + 0.05 + SKIN_H
Z_PCB1 = Z_PCB0 + PCB_T
BAT_X0, BAT_X1, BAT_HW = -13.6, 7.4, 5.0   # 3.0 x 10 x 21 mm cell (no-button option)
