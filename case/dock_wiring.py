"""Wiring picture of the dock, seen from below (upside down, lid off). Positions come from pod.py / dock.py."""
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle
import pod as P, dock as D
fig, ax = plt.subplots(figsize=(11, 8))
ax.add_patch(Rectangle((-26, -16), 52, 32, fc="#c9d0d6", ec="k")); ax.add_patch(Rectangle((-17.5, -9), 33, 18, fc="white", ec="k"))
pin = P.DOCK_PINS; R, B, Y = "#d02020", "#222222", "#d08a00"
bx = D.BTN[0]
ax.add_patch(Rectangle((bx - 3.15, -14.5), 6.3, 5.6, fc="#555555")); ax.text(bx, -11.8, "button", color="w", ha="center", va="center")
def w(p, c): ax.plot(*zip(*p), color=c, lw=3, solid_capstyle="round", zorder=2)
j = (-3.0, 5.5)                                        # joint after the fuse
w([(10, 16), (10, 7.4), (6.0, 7.4)], R); ax.add_patch(Rectangle((1.5, 6.0), 4.5, 2.4, fc="#f0c020", ec="k", zorder=3)); ax.text(3.75, 7.2, "fuse", ha="center", va="center", zorder=4)
w([(1.5, 7.2), (j[0], 7.2), j, (j[0], 1.25), pin["dock +5V"]], R)
w([j, (bx - 2, 5.5), (bx - 2, -8.9)], R); ax.add_patch(Circle(j, .45, color=R, zorder=4))
w([(11.5, 16), (13.5, 7), (13.5, -1.25), pin["dock GND"]], B)
w([(bx + 2, -8.9), (bx + 2, -5.6), (9.1, -5.6), pin["dock RESET"]], Y)
for k, (x, y) in pin.items():
    ax.add_patch(Circle((x, y), .6, fc="#ffd860", ec="k", zorder=5))
for (x, y), t, c in ((pin["dock +5V"], "+5 V", R), (pin["dock GND"], "GND", B), (pin["dock RESET"], "RESET", Y)):
    ax.text(x - 1.0, y - .55, t, color=c, ha="right", va="center", fontsize=11, weight="bold", zorder=6)
ax.text(10.8, 17.6, "USB cable: red = +5 V, black = GND\n(back wall)", ha="center", va="center"); ax.text(bx, -17.4, "front, button side", ha="center", va="center")
for x, y in D.LEGS: ax.add_patch(Circle((x, y), .9, fc="w", ec="k"))
ax.set_xlim(-28, 28); ax.set_ylim(20, -19); ax.set_aspect("equal"); ax.set_axis_off()   # y turned over: seen from below
ax.set_title("Dock wiring, dock UPSIDE DOWN and lid off", fontsize=14)
fig.savefig(D.OUT + "/dock_wiring.png", dpi=110, bbox_inches="tight")
