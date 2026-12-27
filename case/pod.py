"""Parametric screenless fitness-band pod (build123d). All mm.
Frame: X = long axis (strap runs along X), Y = width, Z = up from skin (z=0 is skin surface).
Run:  .venv/bin/python pod.py   -> exports/ (STEP, STL, PNG) + stack/fit report
"""
import csv, os, math
from build123d import *

# ------------------------------------------------------------------ PARAMETERS
# outside
L, W = 40.0, 26.0              # outside footprint
R_OUT = 4.5                    # plan-view corner radius (rev 7: was 5.5, which left 0.04 mm of wall at the cavity corners)
FIL_TOP, FIL_BOT = 1.0, 0.6    # top-edge / skin-edge fillets (rev 7: top was 1.5, the cavity corners broke through)
CORNER_WALL = 0.9              # least wall at the rounded corners
# walls
T_BOT = 1.0                    # bottom cover thickness
T_TOP = 1.0                    # top wall thickness (rev 5: back to 1.0, the thin flash gave the height back)
T_WALL = 1.2                   # side wall
# internals
BAT = (31.0, 20.5, 5.3); BAT_SWELL = 0.3     # LiPo 502030 max L,W,T (+swell above)
PCB_SKIN_COMP = 0.7            # cover top to PCB; taller skin-side parts get pockets in the cover
PCB_TOP_GAP = 2.0              # PCB top to battery. Tallest: the radio module 1.65 (rev 5: the flash is now 0.8 mm)
SOLDER = 0.05                  # added to every part height
PART_CLR = 0.1                 # air between a skin-side part and its pocket floor
POCKET_MARGIN = 0.3            # pocket larger than the part body, each side
MOD = (22.3, 15.5, 1.65)       # Holyiot YJ-18039 (real size), top side, antenna end toward +X
ANT_LEN = 5.5                  # antenna strip depth at the module's +X short edge [DS holyiot p.9 + DESIGN 2.1]
MOD_END_GAP = 0.1              # module end to inner wall
ANT_KO_SIDE = 1.0              # extra keep-out beyond antenna strip width, each side (y)
PCB = (30.8, 22.0, 0.8)        # PCB stops at the antenna strip start: NO PCB / copper under the antenna strip
MOTOR_D, MOTOR_T = 8.0, 2.5    # coin motor, sits in PCB cut-out
MOTOR_CLR = 0.2
PCB_CORNER_NOTCH = 3.0         # PCB corner notches for screw bosses (-X corners only)
BAT_GAP_NEG = 0.2              # battery to -X inner wall
CAV_R = 1.5                    # shell cavity plan-view corner radius (rev 3: tight corners so a full sharp-cornered pouch clears)
BAT_X = -(L / 2 - T_WALL) + BAT_GAP_NEG + BAT[0] / 2   # battery pushed fully to -X end
# sealing
OR_CS = 0.9                    # nitrile cord/O-ring cross-section
OR_GW, OR_GD = 1.2, 0.65       # groove width / depth (~28 % squeeze)
OR_HALF = (L / 2 - 1.1, 11.9); OR_RAD = 11.0   # groove centreline half-extents / corner radius
LEDGE_H = PCB_SKIN_COMP        # thick-wall ledge height under PCB
# screws M1.4 self tapping
# -X corners: M1.4 screws; +X corners: plastic glue pegs (no metal near antenna)
BOSS_XY = (L / 2 - 2.6, 10.4); BOSS_D = 2.6; PILOT_D = 1.2; SCREW_CLR = 1.6; HEAD_D = 2.5; HEAD_DEPTH = 0.6
PEG_D = 1.5; PEG_HOLE_D = 1.7; PEG_H = 2.0
# optical
WIN = (12.0, 10.0); WIN_PLATE_T = 0.6; WIN_POCKET_CLR = 0.8   # clear plate (outer pocket)
BARRIER = (6.4, 5.0, 0.8)      # outer x,y of LED-chamber ring, wall thickness
BARRIER_H = PCB_SKIN_COMP
# contacts / misc
CONTACT_D = 4.0; CONTACT_POCKET_D = 5.2; CONTACT_POCKET_DEPTH = 0.4   # top finger contact
# back ECG contacts (rev 6): a turned "mushroom", head on the SKIN side in a shallow recess, stem through the cover.
# Board pads E1/E3 (2.6 x 2.6 at y +-8.2) stay; the stem covers part of them, foam or a spring makes the joint
BACK_CONTACTS = [(-12.1, 6.8), (-12.1, -6.8)]
BACK_PADS = [(-12.5, 8.2), (-12.5, -8.2)]; BACK_PAD = 2.6
BACK_HEAD_D = 5.4; BACK_HEAD_T = 0.25; BACK_RECESS_D = 5.5      # 0.40 of cover left where a part pocket (0.65) crosses it
BACK_STEM_D = 3.2; BACK_HOLE_D = 3.3; BACK_STEM_TOP = 0.95
TOP_CONTACT = (-8.0, 0.0)
# dock pins: solid steel, glued in and flush with the skin face (no open holes). Shaft Ø1.1, flange inside
DOCK_PINS = {"dock +5V": (9.5, 1.25), "dock GND": (9.5, -1.25), "dock RESET": (9.1, -3.1)}   # over J1.1, J1.2, J4
PIN_D, PIN_HOLE_D, PIN_FL_D, PIN_SEAT_D, PIN_SEAT, PIN_TOP = 1.1, 1.2, 1.5, 1.7, 0.4, 0.95
TEMP_C = (0.0, 8.0); TEMP_D = 3.2; TEMP_FLANGE_D = 4.6; TEMP_FLANGE_T = 0.4   # Cu/Ni-plated slug (Ø3.0 shaft, Ø4.4 flange) epoxied in a through hole
BTN_C = (-6.0, 3.3); BTN_D = 3.0; BTN_SPOT_D = 5.0; BTN_SPOT_DEPTH = 0.4
BUTTON_HOLE = False            # no button: reset is a dock pin (rev 5)
MOTOR_C = (-12.5, 0.0)
TEMP_SLUG_TOP = 0.65           # slug stops here: the TMP117 above it reaches down to 0.85
# rib supports: the LED-chamber ring would otherwise be a loose part. -x and +y have no photodiode
BRIDGE_W = 0.7
# strap lugs for a 20 mm strap, printed with the shell, outside the 40 mm body
LUG_GAP = 20.2; LUG_T = 2.3; LUG_X = 23.6; LUG_PIN_X = 22.2; LUG_PIN_D = 1.0; LUG_PIN_DEPTH = 1.2; LUG_Z = (1.0, 5.0)
# key: a notch under ONE lug (+X, +Y). The dock (dock.py) has a rib there: turned round, the pod sits crooked and does not click in
KEY_X = (19.9, 21.2); KEY_TOP = 2.0
# board
BOARD_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "standard", "fab")
BOARD_OX, BOARD_OY = 130.0, 100.0   # KiCad point at the pod centre (band-hw/kicad/gen/layout_cfg.py)

# ------------------------------------------------------------------ DERIVED STACK (z from skin)
z_cover_top = T_BOT
z_pcb_bot = z_cover_top + PCB_SKIN_COMP
z_pcb_top = z_pcb_bot + PCB[2]
z_mod_top = z_pcb_top + MOD[2]
z_bat_bot = z_pcb_top + PCB_TOP_GAP
z_bat_top = z_bat_bot + BAT[2]
z_inner_top = z_bat_top + BAT_SWELL
H = z_inner_top + T_TOP                    # total outside height
BOSS_TOP = z_bat_bot - 0.1
X_IN = L / 2 - T_WALL                      # inner wall x
MOD_X1 = X_IN - MOD_END_GAP                # module antenna end
MOD_X0 = MOD_X1 - MOD[0]
ANT_X0 = MOD_X1 - ANT_LEN                  # antenna strip start; PCB ends here
PCB_X0 = -17.6; PCB_X1 = ANT_X0
BAT_X1 = BAT_X + BAT[0] / 2
ANT_CLEAR_X = MOD_X1 - BAT_X1              # battery-free length at antenna end

# ------------------------------------------------------------------ helpers
def rr(w, h, r, z0, z1):
    return Pos(0, 0, z0) * extrude(RectangleRounded(w, h, r), amount=z1 - z0)
def box(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)
def cyl(x, y, d, z0, z1):
    return Pos(x, y, z0) * Cylinder(d / 2, z1 - z0, align=(Align.CENTER, Align.CENTER, Align.MIN))
corners = [(sx, sy) for sx in (1, -1) for sy in (1, -1)]

# ------------------------------------------------------------------ TOP SHELL (z from T_BOT to H)
def make_cavity():
    """space for the battery and board; its corners follow the outside corners so that CORNER_WALL stays"""
    z = (z_cover_top + LEDGE_H, z_inner_top)
    return rr(L - 2 * T_WALL, W - 2 * T_WALL, CAV_R, *z) & rr(L - 2 * CORNER_WALL, W - 2 * CORNER_WALL, R_OUT - CORNER_WALL, *z)

def thin_wall(t):
    """volume of the cavity that lies nearer than t to the outside skin (0 = wall is at least t everywhere)"""
    keep = rr(L - 2 * t, W - 2 * t, R_OUT - t, z_cover_top - 1, H - t)
    if FIL_TOP > t: keep = fillet(keep.edges().filter_by(Axis.Z, reverse=True).filter_by(lambda e: abs(e.center().Z - H + t) < 1e-3), FIL_TOP - t)
    v = (make_cavity() - keep); return v.volume if v else 0.0

def make_shell():
    outer = rr(L, W, R_OUT, z_cover_top, H)
    outer = fillet(outer.edges().filter_by(Axis.Z, reverse=True).filter_by(lambda e: abs(e.center().Z - H) < 1e-3), FIL_TOP)
    for sx, sy in corners:                               # strap lugs
        y0, y1 = sorted((sy * LUG_GAP / 2, sy * (LUG_GAP / 2 + LUG_T)))
        x0, x1 = sorted((sx * 15.0, sx * LUG_X))
        lug = box(x0, x1, y0, y1, *LUG_Z)
        lug = fillet(lug.edges().filter_by(Axis.Y).filter_by(lambda e: abs(e.center().X - sx * LUG_X) < 1e-3), 1.5)
        yb0, yb1 = sorted((sy * LUG_GAP / 2, sy * (LUG_GAP / 2 + LUG_PIN_DEPTH)))
        lug = lug - Pos(sx * LUG_PIN_X, (yb0 + yb1) / 2, sum(LUG_Z) / 2 - 0.2) * Rot(X=90) * Cylinder(LUG_PIN_D / 2, yb1 - yb0 + 0.02)
        if sx > 0 and sy > 0:
            lug = lug - box(*KEY_X, y0 - 0.1, y1 + 0.1, 0, KEY_TOP)
        outer = outer + lug
    cav = make_cavity()
    # lower ledge cavity: inboard of O-ring groove (ledge covers groove)
    inner_half = (OR_HALF[0] - OR_GW / 2 - 0.5, OR_HALF[1] - OR_GW / 2 - 0.5)
    cav_low = rr(2 * inner_half[0], 2 * inner_half[1], OR_RAD - 1.1, z_cover_top - 0.01, z_cover_top + LEDGE_H + 0.01)
    shell = outer - cav - cav_low
    for sx, sy in corners:                               # bosses (short, below battery)
        b = cyl(sx * BOSS_XY[0], sy * BOSS_XY[1], BOSS_D, z_cover_top, BOSS_TOP)
        shell = shell + b
        if sx < 0:   # screw pilot (-X end)
            shell = shell - cyl(sx * BOSS_XY[0], sy * BOSS_XY[1], PILOT_D, z_cover_top - 0.01, BOSS_TOP - 0.4)
        else:        # plastic peg hole (+X end, antenna side: no screws)
            shell = shell - cyl(sx * BOSS_XY[0], sy * BOSS_XY[1], PEG_HOLE_D, z_cover_top - 0.01, z_cover_top + PEG_H + 0.3)
    # top finger contact: through hole + inner flange pocket
    shell = shell - cyl(*TOP_CONTACT, CONTACT_D - 0.8, z_inner_top - 0.1, H + 0.1)
    shell = shell - cyl(*TOP_CONTACT, CONTACT_POCKET_D, z_inner_top - 0.1, z_inner_top + CONTACT_POCKET_DEPTH)
    if BUTTON_HOLE:
        # button hole in +Y wall w/ outer spot-face for silicone boot
        y_in = W / 2 - T_WALL
        shell = shell - Pos(BTN_C[0], W / 2 - T_WALL / 2, z_pcb_top + BTN_C[1] - 2.5 + 0.0) * Rot(X=90) * Cylinder(BTN_D / 2, T_WALL + 1)
        shell = shell - Pos(BTN_C[0], W / 2 + 0.1 - BTN_SPOT_DEPTH / 2 + 0.0, z_pcb_top + BTN_C[1] - 2.5) * Rot(X=90) * Cylinder(BTN_SPOT_D / 2, BTN_SPOT_DEPTH + 0.2)
    return shell

# ------------------------------------------------------------------ BOTTOM COVER (z 0..T_BOT)
def make_cover():
    c = rr(L, W, R_OUT, 0, T_BOT)
    c = fillet(c.edges().filter_by(lambda e: abs(e.center().Z) < 1e-3).filter_by(Axis.Z, reverse=True), FIL_BOT)
    # O-ring groove
    gcl = rr(2 * OR_HALF[0] + OR_GW, 2 * OR_HALF[1] + OR_GW, OR_RAD + OR_GW / 2, T_BOT - OR_GD, T_BOT + 0.01)
    gin = rr(2 * OR_HALF[0] - OR_GW, 2 * OR_HALF[1] - OR_GW, OR_RAD - OR_GW / 2, T_BOT - OR_GD - 0.01, T_BOT + 0.02)
    c = c - (gcl - gin)
    # screws: clearance hole + head counterbore from skin side
    for sx, sy in corners:
        x, y = sx * BOSS_XY[0], sy * BOSS_XY[1]
        if sx < 0:
            c = c - cyl(x, y, SCREW_CLR, -0.1, T_BOT + 0.1) - cyl(x, y, HEAD_D, -0.1, HEAD_DEPTH)
        else:        # glue peg (printed with cover)
            c = c + cyl(x, y, PEG_D, T_BOT - 0.01, T_BOT + PEG_H)
    # optical window: through opening minus barrier ring + LED chamber, outer plate pocket
    wx, wy = WIN
    opening = box(-wx / 2, wx / 2, -wy / 2, wy / 2, -0.1, T_BOT + 0.1)
    bx, by, bt = BARRIER
    c = c - box(-wx / 2, wx / 2, -wy / 2, wy / 2, -0.1, T_BOT + 0.1)
    c = c - box(-(wx + WIN_POCKET_CLR) / 2, (wx + WIN_POCKET_CLR) / 2, -(wy + WIN_POCKET_CLR) / 2, (wy + WIN_POCKET_CLR) / 2, -0.1, WIN_PLATE_T)
    # opaque LED chamber wall from the skin to the PCB: it passes through the window, or the clear plate would carry
    # LED light under it to the photodiodes
    c = c + (box(-bx / 2, bx / 2, -by / 2, by / 2, 0, T_BOT + BARRIER_H) - box(-bx / 2 + bt, bx / 2 - bt, -by / 2 + bt, by / 2 - bt, -0.1, T_BOT + BARRIER_H + 0.1))
    # two bridges hold it, above the window plate
    c = c + box(-wx / 2 - 0.2, -bx / 2 + 0.1, -BRIDGE_W / 2, BRIDGE_W / 2, WIN_PLATE_T, T_BOT)
    c = c + box(-BRIDGE_W / 2, BRIDGE_W / 2, by / 2 - 0.1, wy / 2 + 0.2, WIN_PLATE_T, T_BOT)
    # ECG/EDA contacts: stem hole + head recess on the skin side
    for (x, y) in BACK_CONTACTS:
        c = c - cyl(x, y, BACK_HOLE_D, -0.1, T_BOT + 0.1) - cyl(x, y, BACK_RECESS_D, -0.1, BACK_HEAD_T)
    # skin-temp spot: through hole + inside flange pocket for a thermally conductive metal slug (no thin wall)
    c = c - cyl(*TEMP_C, TEMP_D, -0.1, T_BOT + 0.1) - cyl(*TEMP_C, TEMP_FLANGE_D, TEMP_SLUG_TOP - TEMP_FLANGE_T, T_BOT + 0.1)
    # dock pins: through hole + seat for the inner flange
    for x, y in DOCK_PINS.values():
        c = c - cyl(x, y, PIN_HOLE_D, -0.1, T_BOT + 0.1) - cyl(x, y, PIN_SEAT_D, T_BOT - PIN_SEAT, T_BOT + 0.1)
    for p in pockets():
        c = c - p[1]
    return c

def make_window():
    """the clear plate under the photodiodes: a frame around the LED chamber wall"""
    wx, wy = WIN
    hx, hy = (wx + WIN_POCKET_CLR) / 2 - 0.1, (wy + WIN_POCKET_CLR) / 2 - 0.1
    return box(-hx, hx, -hy, hy, 0, WIN_PLATE_T) - box(-BARRIER[0] / 2 - 0.05, BARRIER[0] / 2 + 0.05, -BARRIER[1] / 2 - 0.05, BARRIER[1] / 2 + 0.05, -0.1, WIN_PLATE_T + 0.1)

def make_window_led():
    """the clear insert inside the LED chamber wall"""
    hx, hy = BARRIER[0] / 2 - BARRIER[2] - 0.05, BARRIER[1] / 2 - BARRIER[2] - 0.05
    return box(-hx, hx, -hy, hy, 0, WIN_PLATE_T)

# ------------------------------------------------------------------ the real board (band-hw/kicad/fab)
# body (x, y at rotation 0, height) in mm, maximum where a datasheet gives it; "?" = typical for the package
PKG = {
    "C_0402_1005Metric": (1.0, 0.5, 0.55), "C_0603_1608Metric": (1.6, 0.8, 0.9), "C_0805_2012Metric": (2.0, 1.25, 1.45),
    "R_0402_1005Metric": (1.0, 0.5, 0.4), "D_0402_1005Metric": (1.0, 0.6, 0.55), "D_SOD-123": (3.8, 1.6, 1.35),
    "D_SOD-123F": (3.6, 1.8, 1.1), "L_0805_2012Metric": (2.0, 1.25, 1.25), "L_0603_1608Metric": (1.6, 0.8, 0.85),
    "SOT-23": (2.5, 2.9, 1.25), "SOT-563": (1.6, 1.6, 0.6), "WSON-8_6x5mm_P1.27mm_W25Q128JWP_noEP": (6.1, 5.1, 0.8),   # W25Q128JW p.67
    "SOT-363_SC-70-6": (2.2, 2.1, 1.1),
    "QFN-32-1EP_5x5mm_P0.5mm_EP3.5x3.5mm_nPM1300": (5.0, 5.0, 0.9),     # nPM1300 PS 9.2.1
    "WLCSP-33_ADPD4101_CB-33-1": (3.2, 3.2, 0.56),                       # ADPD4101 outline drawing
    "WSON-6_2x2mm_P0.65mm_TMP117_DRV0006B_noEP": (2.0, 2.0, 0.8),        # TMP117 p.40
    "Bosch_LGA-14_3x2.5mm_P0.5mm_BMI270_DS8.3": (3.0, 2.5, 0.88),        # BMI270 0.83 nominal
    "OSRAM_SFH7016": (1.85, 1.65, 0.7), "OSRAM_SFH2703": (3.2, 2.0, 0.7),  # 0.6 +- 0.1
    "LED_RGB_Everlight_19-237_1.6x1.6mm": (1.6, 1.6, 0.7),
}
NOT_FITTED = {"C15", "R5", "R6", "R9"}  # DNP on the schematic
FLAT = ("Contact_Pad", "custom_TP", "custom_E", "custom_J1", "custom_M1", "custom_BT1", "Holyiot")  # pads, or modelled elsewhere

def board_parts():
    """[(ref, side, x0, x1, y0, y1, height)] in pod coordinates, from the placement file"""
    out = []
    with open(os.path.join(BOARD_DIR, "band_pos_all.csv")) as f:
        for r in csv.DictReader(f):
            if r["Package"].startswith(FLAT):
                continue
            w, h, t = PKG[r["Package"]]          # an unknown package stops the run
            if round(float(r["Rot"])) % 180:
                w, h = h, w
            x, y = float(r["PosX"]) - BOARD_OX, BOARD_OY + float(r["PosY"])
            out.append((r["Ref"], r["Side"], x - w / 2, x + w / 2, y - h / 2, y + h / 2, t + SOLDER))
    return out

def part_solid(p):
    ref, side, x0, x1, y0, y1, t = p
    z0, z1 = (z_pcb_top, z_pcb_top + t) if side == "top" else (z_pcb_bot - t, z_pcb_bot)
    return box(x0, x1, y0, y1, z0, z1)

def pockets():
    """pockets in the cover top under skin-side parts that would touch it (not over the window)"""
    out = []
    for p in board_parts():
        ref, side, x0, x1, y0, y1, t = p
        floor = z_pcb_bot - t - PART_CLR
        over_window = abs(x0) < WIN[0] / 2 and abs(x1) < WIN[0] / 2 and abs(y0) < WIN[1] / 2 and abs(y1) < WIN[1] / 2
        if side == "bottom" and floor < T_BOT and not over_window:
            m = POCKET_MARGIN
            out.append((ref, box(x0 - m, x1 + m, y0 - m, y1 + m, floor, T_BOT + 0.1), floor))
    return out

def metal():
    """the glued-in contacts and the temperature slug: shaft flush with the skin, flange in its seat"""
    out = {}
    for ref, (x, y) in zip(("contact E1", "contact E3"), sorted(BACK_CONTACTS, key=lambda c: -c[1])):
        out[ref] = cyl(x, y, BACK_STEM_D, 0, BACK_STEM_TOP) + cyl(x, y, BACK_HEAD_D, 0, BACK_HEAD_T)
    for ref, (x, y) in DOCK_PINS.items():
        out[ref] = cyl(x, y, PIN_D, 0, PIN_TOP) + cyl(x, y, PIN_FL_D, T_BOT - PIN_SEAT, PIN_TOP)
    out["temp slug"] = cyl(*TEMP_C, TEMP_D - 0.2, 0, TEMP_SLUG_TOP) + cyl(*TEMP_C, 4.4, TEMP_SLUG_TOP - TEMP_FLANGE_T, TEMP_SLUG_TOP)
    return out

def board_step():
    """the routed board as exported by KiCad, moved into the pod frame"""
    b = import_step(os.path.join(BOARD_DIR, "band.step"))
    return b.moved(Location((-BOARD_OX, BOARD_OY, z_pcb_bot + 0.08)))

# ------------------------------------------------------------------ placeholder internals (fit check)
def internals():
    # full rectangular pouch envelope (max L x W x T, sharp corners) + swell clearance above
    bat = box(BAT_X - BAT[0] / 2, BAT_X1, -BAT[1] / 2, BAT[1] / 2, z_bat_bot, z_bat_top + BAT_SWELL)
    pcb = box(PCB_X0, PCB_X1, -PCB[1] / 2, PCB[1] / 2, z_pcb_bot, z_pcb_top)
    n = PCB_CORNER_NOTCH
    for sy in (1, -1):
        pcb = pcb - box(PCB_X0 - 1, PCB_X0 + n, sy * PCB[1] / 2 - (n if sy > 0 else 0) - (0 if sy > 0 else 1), sy * PCB[1] / 2 + (1 if sy > 0 else 0) + (0 if sy > 0 else n), z_pcb_bot - 1, z_pcb_top + 1)
    pcb = pcb - cyl(*MOTOR_C, MOTOR_D + 2 * MOTOR_CLR, z_pcb_bot - 1, z_pcb_top + 1)
    mod = box(MOD_X0, MOD_X1, -MOD[1] / 2, MOD[1] / 2, z_pcb_top, z_mod_top)
    motor = cyl(*MOTOR_C, MOTOR_D, z_cover_top + 0.1, z_cover_top + 0.1 + MOTOR_T)
    return dict(battery=bat, pcb=pcb, module=mod, motor=motor)

def vol_int(a, b):
    try:
        r = a & b
        return r.volume if r is not None else 0.0
    except Exception:
        return float('nan')

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "exports"); os.makedirs(out, exist_ok=True)
    shell, cover, win, led = make_shell(), make_cover(), make_window(), make_window_led()
    printed = (("top_shell", shell), ("bottom_cover", cover), ("window_plate", win), ("window_led", led))
    for name, p in printed:
        export_step(p, f"{out}/{name}.step"); export_stl(p, f"{out}/{name}.stl", tolerance=0.01, angular_tolerance=0.1)
    parts = board_parts(); solids = {p[0]: part_solid(p) for p in parts if p[0] not in NOT_FITTED and p[0] != "U1"}
    step = board_step()
    pcb = [c for c in step.children if c.label.endswith("PCB")][0].moved(step.location)
    inner = internals()
    bat, mod, motor = inner["battery"], inner["module"], inner["motor"]
    bad = []
    def none(what, a, b, limit=0.005):
        v = vol_int(a, b)
        if not v <= limit:
            bad.append(f"{what}: {v:.3f} mm3")
    if thin_wall(0.85) > 1e-4:
        bad.append(f"shell wall under 0.85 mm: {thin_wall(0.85):.4f} mm3 of cavity too near the outside")
    print(f"shell wall at least 0.85 mm: {thin_wall(0.85) <= 1e-4}")
    bb = Compound([shell, cover]).bounding_box()
    body = vol_int(rr(L, W, R_OUT, 0, H), box(-L, L, -W, W, 0, H))
    print(f"OUTSIDE body {L} x {W} x {H:.2f}; with strap lugs {bb.size.X:.1f} x {bb.size.Y:.1f} x {bb.size.Z:.2f} mm")
    for name, p in printed:
        print(f"  {name}: {len(p.solids())} solid(s), valid {p.is_valid}")
        if len(p.solids()) != 1:
            bad.append(f"{name} is {len(p.solids())} pieces")
    pb = pcb.bounding_box()
    print(f"PCB from STEP: x {pb.min.X:.2f}..{pb.max.X:.2f}, y {pb.min.Y:.2f}..{pb.max.Y:.2f}, z {pb.min.Z:.2f}..{pb.max.Z:.2f}")
    if abs(pb.size.Z - PCB[2]) > 0.15:
        bad.append(f"board thickness {pb.size.Z:.2f} mm, the case is drawn for {PCB[2]}")
    # the table of bodies against the models KiCad has
    worst = (0, "")
    for c in step.children:
        if c.label.endswith("PCB"):
            continue
        q = c.moved(step.location).bounding_box(); cx, cy = (q.min.X + q.max.X) / 2, (q.min.Y + q.max.Y) / 2
        side = "top" if (q.min.Z + q.max.Z) / 2 > z_pcb_bot + PCB[2] / 2 else "bottom"
        near = min((p for p in parts if p[1] == side), key=lambda p: math.hypot((p[2] + p[3]) / 2 - cx, (p[4] + p[5]) / 2 - cy))
        tall = (q.max.Z - z_pcb_top) if side == "top" else (z_pcb_bot - q.min.Z)
        if tall - near[6] > worst[0]:
            worst = (tall - near[6], f"{near[0]} {c.label}")
    print(f"STEP models: {len(step.children) - 1}; tallest excess over the table {worst[0]:.2f} mm ({worst[1] or 'none'})")
    for ref, s in solids.items():
        none(f"{ref} - battery", s, bat); none(f"{ref} - shell", s, shell); none(f"{ref} - cover", s, cover)
        none(f"{ref} - motor", s, motor)
    for what, a in (("battery", bat), ("module", mod), ("motor", motor), ("pcb", pcb)):
        none(f"{what} - shell", a, shell); none(f"{what} - cover", a, cover)
    for name, m in metal().items():
        none(f"{name} - cover", m, cover); none(f"{name} - pcb", m, pcb); none(f"{name} - motor", m, motor)
        for ref, s in solids.items():
            none(f"{name} - {ref}", m, s)
    none("battery - pcb", bat, pcb); none("battery - module", bat, mod); none("battery - motor", bat, motor)
    none("motor - pcb", motor, pcb)
    top_h = max((p[6], p[0]) for p in parts if p[1] == "top" and p[0] not in NOT_FITTED and p[0] != "U1")
    print(f"TOP side: tallest fitted part {top_h[1]} {top_h[0]:.2f} mm, gap to battery {PCB_TOP_GAP} -> {PCB_TOP_GAP - top_h[0]:.2f} mm; "
          f"module {MOD[2]}; swell room {BAT_SWELL} mm")
    for p in parts:
        if p[0] in NOT_FITTED:
            v = vol_int(part_solid(p), bat)
            if v > 0.005:
                print(f"  not fitted, would collide with the battery: {p[0]} {p[6]:.2f} mm, {v:.2f} mm3")
    pk = pockets()
    print("POCKETS in the cover (part: cover left under it, mm): " + ", ".join(f"{r}: {f:.2f}" for r, _, f in pk))
    groove = rr(2 * OR_HALF[0] + OR_GW, 2 * OR_HALF[1] + OR_GW, OR_RAD + OR_GW / 2, 0, T_BOT) - rr(2 * OR_HALF[0] - OR_GW, 2 * OR_HALF[1] - OR_GW, OR_RAD - OR_GW / 2, -0.1, T_BOT + 0.1)
    holes = [cyl(x, y, BACK_HOLE_D, 0, T_BOT) for x, y in BACK_CONTACTS] + [cyl(*TEMP_C, TEMP_FLANGE_D, 0, T_BOT)]
    for ref, s, floor in pk:
        none(f"pocket {ref} - O-ring groove", s, groove)
        for k, h in enumerate(holes):
            if vol_int(s, h) > 0.005:
                print(f"  note: pocket {ref} opens into contact/slug seat {k}")
    ko = box(ANT_X0, MOD_X1 + 0.5, -(MOD[1] / 2 + ANT_KO_SIDE), MOD[1] / 2 + ANT_KO_SIDE, -1, H + 1)
    none("antenna keep-out - battery", bat, ko); none("antenna keep-out - pcb", pcb, ko); none("antenna keep-out - motor", motor, ko)
    for ref, s in solids.items():
        none(f"antenna keep-out - {ref}", s, ko)
    print(f"ANTENNA strip x {ANT_X0:.1f}..{MOD_X1:.1f}; battery ends x {BAT_X1:.2f} ({ANT_CLEAR_X:.2f} mm free)")
    # optics: parts over the window must be inside it and outside the chamber wall
    for p in parts:
        ref, x0, x1, y0, y1 = p[0], *p[2:6]
        if ref[:2] == "PD":
            gx = max(BARRIER[0] / 2 - min(abs(x0), abs(x1)), 0) if x0 * x1 > 0 else BARRIER[0]
            gy = max(BARRIER[1] / 2 - min(abs(y0), abs(y1)), 0) if y0 * y1 > 0 else BARRIER[1]
            edge = min(WIN[0] / 2 - max(abs(x0), abs(x1)), WIN[1] / 2 - max(abs(y0), abs(y1)))
            none(f"{ref} - chamber wall", solids[ref], box(-BARRIER[0] / 2, BARRIER[0] / 2, -BARRIER[1] / 2, BARRIER[1] / 2, 0, z_pcb_bot))
            print(f"  {ref}: {edge:.2f} mm inside the window edge")
        if ref in ("D1", "D2"):
            m = min(BARRIER[0] / 2 - BARRIER[2] - max(abs(x0), abs(x1)), BARRIER[1] / 2 - BARRIER[2] - max(abs(y0), abs(y1)))
            print(f"  {ref}: {m:.2f} mm inside the chamber wall")
            if m < 0:
                bad.append(f"{ref} under the chamber wall")
    heads = [cyl(x, y, BACK_RECESS_D, 0, BACK_HEAD_T) for x, y in BACK_CONTACTS]
    gcut = groove & box(-L, L, -W, W, T_BOT - OR_GD, T_BOT + 0.1)
    for k, (x, y), (px, py), hd in zip(("E1", "E3"), BACK_CONTACTS, BACK_PADS, heads):
        r = BACK_STEM_D / 2; h = BACK_PAD / 2
        c_pad = box(px - h, px + h, py - h, py + h, 0, 1); c_over = vol_int(c_pad, cyl(x, y, BACK_STEM_D, 0, 1))
        c_wall = hd.distance_to(gcut); c_area = math.pi * BACK_HEAD_D ** 2 / 4
        c_left = min([f for ref, s, f in pk if vol_int(box(*[v for q in [s.bounding_box()] for v in (q.min.X, q.max.X, q.min.Y, q.max.Y)], 0, BACK_HEAD_T), hd) > 0.001] + [T_BOT]) - BACK_HEAD_T
        c_win = hd.distance_to(box(-(WIN[0] + WIN_POCKET_CLR) / 2, (WIN[0] + WIN_POCKET_CLR) / 2, -(WIN[1] + WIN_POCKET_CLR) / 2, (WIN[1] + WIN_POCKET_CLR) / 2, 0, WIN_PLATE_T))
        c_scr = min(hd.distance_to(cyl(-BOSS_XY[0], sy * BOSS_XY[1], HEAD_D, 0, HEAD_DEPTH)) for sy in (1, -1))
        print(f"CONTACT {k} at ({x}, {y}): {c_area:.1f} mm2 on the skin; stem over {c_over:.1f} mm2 of the pad, {z_pcb_bot - BACK_STEM_TOP:.2f} mm below it (spring or foam); "
              f"cover left above the head {c_left:.2f}, to the O-ring groove {c_wall:.2f}, window {c_win:.2f}, screw {c_scr:.2f} mm")
        if c_left < 0.39 or c_wall < 0.35 or c_win < 0.8 or c_scr < 0.8 or c_over < 3:
            bad.append(f"contact {k}: too little left around it")
    ms = metal(); names = list(ms)
    for i, a_ in enumerate(names):
        for b_ in names[i + 1:]:
            if ms[a_].distance_to(ms[b_]) < 0.3:
                bad.append(f"{a_} and {b_} only {ms[a_].distance_to(ms[b_]):.2f} mm apart")
    for ref, m in ms.items():
        if ref.startswith("dock"):
            near = min((m.distance_to(q), r_) for r_, q in solids.items())
            gap = min((m.distance_to(ms[o]), o) for o in names if o != ref)
            none(f"{ref} - O-ring groove", m, groove)
            print(f"  {ref}: {gap[0]:.2f} mm to {gap[1]}, {near[0]:.2f} mm to part {near[1]}, pad {z_pcb_bot - PIN_TOP:.2f} mm above it (spring or foam)")
    gl = 2 * (2 * OR_HALF[0] - 2 * OR_RAD) + 2 * (2 * OR_HALF[1] - 2 * OR_RAD) + 2 * math.pi * OR_RAD
    print(f"O-ring centreline length {gl:.1f} mm")
    print("COLLISIONS: " + ("none" if not bad else "\n  " + "\n  ".join(bad)))

    asm = Compound(children=[shell, cover, win, led, step, mod, motor, bat] +
                   [s for r, s in solids.items() if r in ("U2", "U3", "U5", "U6", "D1", "D2", "PD1", "PD2", "PD3", "PD4", "LED1")])
    export_step(asm, f"{out}/assembly.step")

    # PNG views
    import numpy as np, matplotlib; matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    from matplotlib.patches import Rectangle
    def draw(ax, solid, color, off=(0, 0, 0), alpha=1.0):
        verts, tris = solid.tessellate(0.05, 0.3)
        v = np.array([(p.X, p.Y, p.Z) for p in verts]) + np.array(off); tri = v[np.array(tris)]
        n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]); n /= (np.linalg.norm(n, axis=1)[:, None] + 1e-9)
        shade = 0.45 + 0.55 * np.clip(np.abs(n @ np.array([0.4, -0.5, 0.75])), 0, 1)
        col = np.array(matplotlib.colors.to_rgb(color))[None, :] * shade[:, None]
        ax.add_collection3d(Poly3DCollection(tri, facecolors=col, edgecolors='none', alpha=alpha))
    def view(fname, items, elev, azim, title):
        fig = plt.figure(figsize=(9, 6.5)); ax = fig.add_subplot(111, projection='3d', computed_zorder=True)
        for p, c, o in items: draw(ax, p, c, o)
        ax.set_xlim(-25, 25); ax.set_ylim(-25, 25); ax.set_zlim(-12, 30); ax.set_box_aspect((50, 50, 42))
        ax.view_init(elev, azim); ax.set_axis_off(); ax.set_title(title); fig.savefig(f"{out}/{fname}", dpi=130, bbox_inches='tight'); plt.close(fig)
    SH, CO, WI = "#4a7fb5", "#c0643c", "#9fd8ee"
    cov = [(cover, CO, (0, 0, 0)), (win, WI, (0, 0, 0)), (led, WI, (0, 0, 0))]
    view("view_shell_top.png", [(shell, SH, (0, 0, 0))], 28, -55, "Top shell (outside)")
    view("view_shell_inside.png", [(shell, SH, (0, 0, 0))], -50, -55, "Top shell (inside / cavity)")
    view("view_cover_inside.png", cov, 62, -65, "Cover: O-ring groove, chamber wall, part pockets")
    view("view_cover_skin.png", cov, -70, -90, "Skin side: window, contacts, dock pins, screws")
    view("view_exploded.png", [(cover, CO, (0, 0, -8)), (win, WI, (0, 0, -11)), (pcb, "#2f7d4a", (0, 0, 0)), (mod, "#888888", (0, 0, 2)),
                               (bat, "#d9d9d9", (0, 0, 8)), (shell, SH, (0, 0, 17))], 16, -55, "Exploded")

    # plan of both board faces against the case, and a section
    fig, axs = plt.subplots(2, 1, figsize=(10, 13))
    for ax, side in zip(axs, ("top", "bottom")):
        ax.set_title(f"{side} face, seen from above (grey: PCB; red dashed: battery; blue: antenna keep-out; green: cover pockets)")
        ax.add_patch(Rectangle((-L / 2, -W / 2), L, W, fill=False, lw=1.5))
        ax.add_patch(Rectangle((PCB_X0, -PCB[1] / 2), PCB[0], PCB[1], color="#dddddd"))
        ax.add_patch(Rectangle((ANT_X0, -(MOD[1] / 2 + ANT_KO_SIDE)), MOD_X1 - ANT_X0, MOD[1] + 2 * ANT_KO_SIDE, color="#99bbff", alpha=.5))
        if side == "top":
            ax.add_patch(Rectangle((MOD_X0, -MOD[1] / 2), MOD[0], MOD[1], fill=False, ec="k"))
            ax.add_patch(Rectangle((BAT_X - BAT[0] / 2, -BAT[1] / 2), BAT[0], BAT[1], fill=False, ec="r", ls="--"))
        else:
            ax.add_patch(Rectangle((-WIN[0] / 2, -WIN[1] / 2), *WIN, fill=False, ec="c"))
            ax.add_patch(Rectangle((-BARRIER[0] / 2, -BARRIER[1] / 2), BARRIER[0], BARRIER[1], fill=False, ec="k", lw=2))
            for r, s, f in pockets():
                q = s.bounding_box(); ax.add_patch(Rectangle((q.min.X, q.min.Y), q.size.X, q.size.Y, fill=False, ec="g"))
            for x, y in BACK_CONTACTS:
                ax.add_patch(plt.Circle((x, y), BACK_HEAD_D / 2, fill=False, ec="m")); ax.add_patch(plt.Circle((x, y), BACK_STEM_D / 2, fill=False, ec="m"))
            for x, y in BACK_PADS:
                ax.add_patch(Rectangle((x - 1.3, y - 1.3), 2.6, 2.6, fill=False, ec="b"))
            ax.add_patch(plt.Circle(TEMP_C, TEMP_FLANGE_D / 2, fill=False, ec="m"))
        ax.add_patch(plt.Circle(MOTOR_C, MOTOR_D / 2, fill=False, ec="orange"))
        for ref, sd, x0, x1, y0, y1, t in parts:
            if sd != side or ref == "U1":
                continue
            ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fill=ref not in NOT_FITTED, fc="#666666", ec="k", lw=.5, alpha=.6))
            if x1 - x0 > 1.4:
                ax.text((x0 + x1) / 2, (y0 + y1) / 2, ref, fontsize=7, ha="center", va="center")
        ax.set_xlim(-25, 25); ax.set_ylim(-14, 14); ax.set_aspect("equal")
    fig.savefig(f"{out}/view_board_plan.png", dpi=130, bbox_inches="tight"); plt.close(fig)
    fig, axs = plt.subplots(4, 1, figsize=(12, 14))
    cuts = ((-6.8, "y = -6.8 (skin contact E3, nPM1300)"), (-3.1, "y = -3.1 (reset pin)"), (0.0, "y = 0 (window, LED chamber, motor)"), (7.4, "y = 7.4 (accelerometer)"))
    things = [(shell, "#4a7fb5"), (cover, "#c0643c"), (win, "#9fd8ee"), (led, "#9fd8ee"), (pcb, "#2f7d4a"), (bat, "#bbbbbb"),
              (mod, "#888888"), (motor, "#e0a030")] + [(m, "#d4a017") for m in metal().values()] + [(s, "#222222") for s in solids.values()]
    for ax, (y, title) in zip(axs, cuts):
        slab = box(-30, 30, y - 0.01, y + 0.01, -1, H + 1)
        for s, c in things:
            r = s & slab
            if r is None:
                continue
            for q in r.solids():
                for f in q.faces().filter_by(Axis.Y):
                    if abs(f.center().Y - (y - 0.01)) > 1e-3:
                        continue
                    v, t = f.tessellate(0.02, 0.3)
                    for tri in t:
                        ax.fill([v[i].X for i in tri], [v[i].Z for i in tri], color=c, lw=0)
        ax.set_title("section " + title); ax.set_xlim(-25, 25); ax.set_ylim(-0.5, H + 0.5); ax.set_aspect("equal")
    fig.savefig(f"{out}/view_section.png", dpi=140, bbox_inches="tight"); plt.close(fig)
    print("exports:", sorted(os.listdir(out)))
