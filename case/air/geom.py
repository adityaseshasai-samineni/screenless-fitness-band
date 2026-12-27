"""Air-size pebble geometry. Outline = traced profile in ../air_fit.py / kicad-air/gen/mech.py (+-0.2 mm, by eye).
Frame: x long axis (+x antenna end), y width, z up from the skin face. mm."""
import os, sys
import numpy as np
from scipy.spatial import cKDTree
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__))))
from mech import _z, _W, _L, R_FRAC, inside_outer, PCB_X0, PCB_X1, PCB_HW, PCB_R, KEEP_X, MOTOR_X

WALL = 0.8


def crown(x):
    return 8.3 - 0.85 * (np.minimum(np.abs(x), 16) / 13.3) ** 2


def pill(z, n=900):
    """closed contour of the outer skin in plan at height z (ignores the crown)"""
    W, L = np.interp(z, _z, _W), np.interp(z, _z, _L)
    r = R_FRAC * W
    s, c = L - r, W - r
    per = 4 * s + 4 * c + 2 * np.pi * r
    pts = []
    segs = [('l', (L, -c), (L, c)), ('a', (s, c), 0), ('l', (s, W), (-s, W)), ('a', (-s, c), 90),
            ('l', (-L, c), (-L, -c)), ('a', (-s, -c), 180), ('l', (-s, -W), (s, -W)), ('a', (s, -c), 270)]
    for seg in segs:
        if seg[0] == 'l':
            a, b = np.array(seg[1]), np.array(seg[2])
            m = max(2, int(n * np.linalg.norm(b - a) / per))
            pts += [a + (b - a) * t for t in np.linspace(0, 1, m, endpoint=False)]
        else:
            m = max(4, int(n * r * np.pi / 2 / per))
            for t in np.radians(seg[2] + np.linspace(0, 90, m, endpoint=False)):
                pts.append(np.array(seg[1]) + r * np.array((np.cos(t), np.sin(t))))
    return np.array(pts)


def _surface():
    pts = []
    for z in np.arange(0, 8.3001, 0.04):
        p = pill(z, 1100)
        keep = z <= crown(p[:, 0])
        pts.append(np.c_[p[keep], np.full(keep.sum(), z)])
    # caps: bottom face z=0 and every surface seen from above / below (shoulders, crown)
    X, Y = np.meshgrid(np.arange(-17.5, 17.5001, 0.07), np.arange(-8.3, 8.3001, 0.07))
    X, Y = X.ravel(), Y.ravel()
    zs = np.arange(0, 8.3001, 0.02)
    W, L = np.interp(zs, _z, _W), np.interp(zs, _z, _L)
    inside = np.zeros((len(zs), len(X)), bool)
    for i, z in enumerate(zs):
        r = R_FRAC * W[i]
        dx, dy = np.abs(X) - (L[i] - r), np.abs(Y) - (W[i] - r)
        inside[i] = (dx <= r) & (dy <= r) & ~((dx > 0) & (dy > 0) & (dx * dx + dy * dy > r * r)) & (z <= crown(X) + 1e-9)
    any_ = inside.any(0)
    lo = zs[inside.argmax(0)]
    hi = zs[len(zs) - 1 - inside[::-1].argmax(0)]
    pts.append(np.c_[X[any_], Y[any_], lo[any_]])
    pts.append(np.c_[X[any_], Y[any_], hi[any_]])
    return np.vstack(pts)


_tree = None


def depth(p):
    """signed distance of points (N,3) below the outer skin (positive inside)"""
    global _tree
    if _tree is None:
        _tree = cKDTree(_surface())
    p = np.atleast_2d(p)
    d, _ = _tree.query(p)
    sign = np.array([1 if inside_outer(*q) else -1 for q in p])
    return d * sign


def box_surface(b, step=0.2):
    x0, x1, y0, y1, z0, z1 = b
    ax = [np.linspace(a, c, max(2, int(np.ceil((c - a) / step)) + 1)) for a, c in ((x0, x1), (y0, y1), (z0, z1))]
    out = []
    for k in range(3):
        for end in (ax[k][0], ax[k][-1]):
            u, v = [ax[i] for i in range(3) if i != k]
            U, V = np.meshgrid(u, v)
            cols = [U.ravel(), V.ravel()]
            cols.insert(k, np.full(U.size, end))
            out.append(np.stack(cols, 1))
    return np.vstack(out)


def cyl_surface(cx, cy, r, z0, z1):
    t = np.linspace(0, 2 * np.pi, 120)
    pts = [np.c_[cx + rr * np.cos(t), cy + rr * np.sin(t), np.full(t.size, z)] for z in np.linspace(z0, z1, 12) for rr in (r,)]
    pts += [np.c_[cx + rr * np.cos(t), cy + rr * np.sin(t), np.full(t.size, z)] for z in (z0, z1) for rr in np.linspace(0, r, 8)]
    return np.vstack(pts)


def pouch_surface(x0, x1, hw, z0, z1, pinch, step=0.2):
    """pouch cell: plan corners cut at 45 deg by `pinch`"""
    p = box_surface((x0, x1, -hw, hw, z0, z1), step)
    ex = np.minimum(p[:, 0] - x0, x1 - p[:, 0])
    ey = hw - np.abs(p[:, 1])
    return p[ex + ey >= pinch - 1e-9]
