"""CAD line drawings (hidden lines removed) from build123d solids, for the drawing sheets."""
import numpy as np
from build123d import Compound, GeomType
from matplotlib.collections import LineCollection

def frame(d, up):
    n = np.array(d, float); n /= np.linalg.norm(n); x = np.cross(up, n); x /= np.linalg.norm(x); return x, np.cross(n, x), n

def lines(shape, d, up):
    """visible and hidden edges, as 2D polylines, looking from direction d"""
    vis, hid = shape.project_to_viewport(tuple(1000 * np.array(d, float) / np.linalg.norm(d)), viewport_up=up, look_at=(0, 0, 0))
    def poly(es):
        out = []
        for e in es:
            n = 2 if e.geom_type == GeomType.LINE else max(8, min(60, int(e.length / .15)))
            out.append([(p.X, p.Y) for p in e.positions([i / (n - 1) for i in range(n)])])
        return out
    return poly(vis), poly(hid)

def view(ax, shape, d, up, at=(0, 0), color="#222", lw=.7, hidden=False):
    v, h = lines(shape, d, up); at = np.array(at)
    if hidden: ax.add_collection(LineCollection([np.array(l) + at for l in h], colors="#999", linewidths=.35, linestyles="--"))
    ax.add_collection(LineCollection([np.array(l) + at for l in v], colors=color, linewidths=lw, capstyle="round"))

def spot(p, d, up, at=(0, 0)):
    x, y, _ = frame(d, up); p = np.array(p, float); return np.array([p @ x, p @ y]) + at

def dim(ax, a, b, off, text, vertical=False, fs=8):
    """dimension from a to b (2D); off = position of the dimension line"""
    k = dict(color="#1a4f8b", lw=.5)
    if vertical:
        for q in (a, b): ax.plot([q[0], off], [q[1], q[1]], **k)
        ax.annotate("", (off, a[1]), (off, b[1]), arrowprops=dict(arrowstyle="<->", lw=.6, color="#1a4f8b", shrinkA=0, shrinkB=0))
        ax.annotate(text, (off, (a[1] + b[1]) / 2), xytext=(-3, 0), textcoords="offset points", rotation=90, ha="right", va="center", fontsize=fs, color="#1a4f8b")
    else:
        for q in (a, b): ax.plot([q[0], q[0]], [q[1], off], **k)
        ax.annotate("", (a[0], off), (b[0], off), arrowprops=dict(arrowstyle="<->", lw=.6, color="#1a4f8b", shrinkA=0, shrinkB=0))
        ax.annotate(text, ((a[0] + b[0]) / 2, off), xytext=(0, 2), textcoords="offset points", ha="center", va="bottom", fontsize=fs, color="#1a4f8b")

def note(ax, p, q, text, fs=8.5, ha="left"):
    ax.annotate(text, p, xytext=q, fontsize=fs, ha=ha, va="center", arrowprops=dict(arrowstyle="-|>,head_width=.12,head_length=.25", lw=.6, color="#a33", shrinkA=1, shrinkB=0))

def sheet(plt, title, sub):
    f = plt.figure(figsize=(420 / 25.4, 297 / 25.4)); f.text(12 / 420, 283 / 297, title, fontsize=16, weight="bold"); f.text(12 / 420, 276 / 297, sub, fontsize=8.5, color="#444")
    ax = f.add_axes([0, 0, 1, 270 / 297]); ax.set_xlim(0, 420); ax.set_ylim(0, 270); ax.axis("off"); return f, ax
