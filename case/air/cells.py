"""Which cells fit the 0.8 mm cavity (design gap 0.1). run: ../.venv/bin/python cells.py"""
import numpy as np, geom as G, parts as P
zb = 0.8 + 0.1 + P.SOLDER + P.MOD_H + P.PCB_T + P.TOPH + P.INSUL
CELLS = [('study 3.0x10x21', 3.0, 10, 21.0), ('3.0x10x20 (e.g. DTP301120 is 11 wide)', 3.0, 10, 20.0),
         ('DTP301120SH 3.0x11x20.5', 3.0, 11, 20.5), ('Renata ICP341018PM 3.7x10.2x19.5', 3.7, 10.2, 19.5),
         ('Akyga LP301020+PCM 3.5x11x22.5', 3.5, 11, 22.5)]
for name, t, w, l in CELLS:
    for er in (0.0, 1.0):
        best = None
        for x1 in (7.4, 7.6):
            p = G.pouch_surface(x1 - l, x1, w / 2, zb, zb + t, 1.0, 0.2)
            x0 = x1 - l
            ex, ey, ez = np.minimum(p[:, 0] - x0, x1 - p[:, 0]), w / 2 - np.abs(p[:, 1]), zb + t - p[:, 2]
            keep = np.ones(len(p), bool)
            for e in (ex, ey):
                keep &= ~((e < er) & (ez < er) & ((er - e) ** 2 + (er - ez) ** 2 > er * er))
            d = (G.depth(p[keep]) - 0.8).min()
            sw = (G.depth(G.box_surface((x1 - .8 * l, x1 - .2 * l, -3, 3, zb + t, zb + t + P.SWELL), 0.3)) - 0.8).min()
            print('%-40s x1=%.1f top-edge r=%.1f: cell %+.2f, swell room left %+.2f mm' % (name, x1, er, d, sw))
