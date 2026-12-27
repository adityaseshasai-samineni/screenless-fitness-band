"""pictures of the solids. run after shell.py: ../.venv/bin/python render.py"""
import os
import numpy as np, matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
from stl import mesh
from build123d import *
H = os.path.dirname(os.path.abspath(__file__)); O = os.path.join(H, 'exports')

asm = import_step(os.path.join(O, 'assembly.step'))
kids = asm.children


def colour(l):
    for k, c in (('shell', 'k'), ('routed', 'green'), ('motor', 'brown'), ('cell', 'blue'), ('contact', 'red'), ('PD', 'purple'), ('U1', 'orange')):
        if k in l:
            return c
    return 'grey'


def draw(ax, plane, proj, title):
    for c in kids:
        sols = c.solids()
        for s in sols:
            try:
                sec = s & plane
            except Exception:
                continue
            if sec is None:
                continue
            for e in sec.edges():
                p = np.array([proj(e.position_at(t)) for t in np.linspace(0, 1, 40 if e.geom_type != GeomType.LINE else 2)])
                ax.plot(p[:, 0], p[:, 1], color=colour(c.label), lw=0.8)
    ax.set_aspect('equal'); ax.set_title(title); ax.grid(alpha=0.2)


big = lambda pl: make_face(Rectangle(60, 60).wire()).moved(pl.location) if False else Face.make_rect(60, 60, pl)
fig, ax = plt.subplots(3, 2, figsize=(18, 14))
for a, y in zip((ax[0, 0], ax[1, 0], ax[2, 0]), (0.0, 4.4, -4.6)):
    draw(a, big(Plane.XZ.offset(-y)), lambda v: (v.X, v.Z), 'section y = %g' % y)
for a, x in zip((ax[0, 1], ax[1, 1]), (-1.6, 5.2)):
    draw(a, big(Plane.YZ.offset(x)), lambda v: (v.Y, v.Z), 'section x = %g' % x)
draw(ax[2, 1], big(Plane.XY.offset(1.4)), lambda v: (v.X, v.Y), 'plan section z = 1.4 (skin-side parts)')
plt.tight_layout(); plt.savefig(os.path.join(O, 'sections.png'), dpi=110)


def view(ax, name, elev, azim):
    m = mesh.Mesh.from_file(os.path.join(O, name + '.stl'))
    tri = m.vectors
    n = m.normals / np.maximum(np.linalg.norm(m.normals, axis=1)[:, None], 1e-9)
    light = np.clip(0.35 + 0.65 * np.abs(n @ np.array((0.3, -0.5, 0.8))), 0, 1)
    ax.add_collection3d(Poly3DCollection(tri, facecolors=plt.cm.bone(light), linewidths=0))
    p = tri.reshape(-1, 3); mid = (p.max(0) + p.min(0)) / 2; r = (p.max(0) - p.min(0)).max() / 2
    ax.set_xlim(mid[0] - r, mid[0] + r); ax.set_ylim(mid[1] - r, mid[1] + r); ax.set_zlim(mid[2] - r, mid[2] + r)
    ax.view_init(elev, azim); ax.set_box_aspect((1, 1, 1)); ax.set_axis_off(); ax.set_title('%s  (%d, %d)' % (name, elev, azim))


fig = plt.figure(figsize=(18, 12))
for i, (nm, e, a) in enumerate((('shell_bottom', 55, -70), ('shell_bottom', -90, -90), ('shell_top', 45, -70), ('shell_top', -60, -90),
                               ('snap_dummy', 20, -75), ('dock', -55, -70))):
    view(fig.add_subplot(2, 3, i + 1, projection='3d'), nm, e, a)
plt.tight_layout(); plt.savefig(os.path.join(O, 'views.png'), dpi=110)
print('ok')
