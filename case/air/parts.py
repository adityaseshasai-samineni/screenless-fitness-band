"""Every body inside the pebble, from the routed board (board_parts.json) plus off-board parts.
Heights are maximum body heights: D = datasheet in ../../datasheets or fetched, A = assumed."""
import json, os
import numpy as np
import geom as G

H = os.path.dirname(os.path.abspath(__file__))
B = json.load(open(os.path.join(H, 'board_parts.json')))

PCB_T, PCB_TOL = 0.8, 0.10          # JLCPCB thickness tolerance below 1.0 mm: +-0.1
SOLDER = 0.05                       # solder standoff under every SMT part (A)
MOD_H, MOD_TOL = 1.00, 0.03         # DS2454 p.15: 1 mm, +-0.03

# name -> (lx, ly, hmax) at footprint rotation 0
BODY = {
    'U1': (8.0, 8.0, MOD_H), 'U2': (3.08, 2.38, 0.512), 'U3': (3.11, 2.14, 0.56), 'U4': (1.6, 1.6, 0.6),
    'U5': (2.0, 2.0, 0.8), 'U6': (3.0, 2.5, 0.83), 'U7': (4.0, 3.0, 0.6),
    'D1': (1.85, 1.65, 0.7), 'D2': (1.85, 1.65, 0.7),                                  # D: 0.6 +-0.1
    'PD1': (3.2, 2.0, 0.7), 'PD2': (3.2, 2.0, 0.7), 'PD3': (3.2, 2.0, 0.7), 'PD4': (3.2, 2.0, 0.7),
    'LED1': (1.6, 1.6, 0.7), 'Q1': (1.0, 0.6, 0.4), 'Q2': (1.0, 0.6, 0.53), 'Q3': (1.0, 0.6, 0.53), 'D3': (1.0, 0.6, 0.5), 'D4': (1.0, 0.6, 0.5),
}
FPH = {'C_0201': (0.6, 0.3, 0.35), 'R_0201': (0.6, 0.3, 0.3), 'C_0402': (1.0, 0.5, 0.65), 'R_0402': (1.0, 0.5, 0.4),
       'D_0402': (1.0, 0.6, 0.5), 'C_0603': (1.6, 0.8, 1.0), 'L_0603': (1.6, 0.8, 0.95)}
PADH = 0.45                         # soldered wire on a pad: solder + 36 AWG enamelled wire (A)


def bodies(zp0):
    """dict name -> (side, box) with the PCB skin face at z = zp0"""
    zp1 = zp0 + PCB_T
    out = {}
    for ref, c in B.items():
        if ref in BODY:
            lx, ly, h = BODY[ref]
        elif c['fp'][:6] in FPH:
            lx, ly, h = FPH[c['fp'][:6]]
        else:                       # wire / test pads
            x0, x1, y0, y1 = c['pads']
            z = (zp0 - PADH, zp0) if c['side'] == 's' else (zp1, zp1 + PADH)
            if ref.startswith('TP') and ref != 'TP9':     # TP9 has a wire, the others are bare
                z = (zp0 - 0.05, zp0) if c['side'] == 's' else (zp1, zp1 + 0.05)   # bare test pads
            out[ref] = (c['side'], (x0, x1, y0, y1) + z)
            continue
        if round(c['rot']) % 180 == 90:
            lx, ly = ly, lx
        x, y = c['x'], c['y']
        h_ = h + SOLDER
        z = (zp0 - h_, zp0) if c['side'] == 's' else (zp1, zp1 + h_)
        out[ref] = (c['side'], (x - lx / 2, x + lx / 2, y - ly / 2, y + ly / 2) + z)
    return out


# ---- off-board parts ---------------------------------------------------------
MOTOR_R, MOTOR_T = 3.5, 2.1         # LCM0720A3134F 7 mm coin, 2.0-2.1 (distributor data)
CELL_T, CELL_W, CELL_L = 3.0, 10.0, 20.0     # including protection board; 21 long does not fit (cells.py)
CELL_X1, CELL_PINCH = 7.4, 1.0
INSUL, SWELL = 0.10, 0.30
TOPH = 0.65                         # tallest thing under the cell: 0.6 parts + 0.05 solder
E3_X = (4.2, 6.6)

# contacts: (x0, x1, y0, y1) on a face; plate 0.2 (skin) / 0.3 (top) mm 316L
SKIN_CONTACTS = {'E1': (-12.6, -9.6, -2.8, 2.8), 'E3': (E3_X[0], E3_X[1], -3.5, 3.5)}      # equal: 16.8 mm2 each
assert abs(3.0 * 5.6 - (E3_X[1] - E3_X[0]) * 7.0) < 0.01
# heat path from the skin to the TMP117: a piece of 316L rod through the floor, flush with both faces; thermal putty on top
SLUG_XY, SLUG_D = (-4.25, 0.0), 1.6
TOP_CONTACTS = {'E2': (-9.0, -3.2, -2.0, 2.0), 'RST': (-2.55, -1.25, -0.8, 0.8),
                'VBUS': (-0.55, 1.25, -1.2, 1.2), 'GND': (2.75, 4.55, -1.2, 1.2)}
