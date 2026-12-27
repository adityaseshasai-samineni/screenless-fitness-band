# Version B case, contacts and dock (Air size), 2026-12-27

Personal use only; no third-party branding. Nothing printed or tried. Outer size unchanged: 34.8 x 16.5 x 8.3 mm,
outline traced from photos (+-0.2 mm), so **print `exports/snap_dummy` and try it in a real band first**.

## Files
`board_dump.py` (KiCad python) -> `board_parts.json`; `geom.py`, `parts.py`, `fit.py` (clearances,
`exports/clearance.txt`), `cells.py`, `shell.py` (STEP/STL: shell_bottom, shell_top, snap_dummy, dock, assembly),
`render.py` (`exports/sections.png`, `views.png`). Python: `../.venv/bin/python`.

## Does it fit
**Yes with conditions** (fit.py, design gap 0.10 under the module):
* Cell <= **3.0 x 10 x 20 mm including protection board** (+0.08 at the -x top corners). 21 mm as a sharp box is 0.18 short
  (fits only if the pouch top edges are rounded >= about 1 mm).
* Six local wall reliefs: wall 0.65 at C13/C14, 0.68-0.69 at C5/L1, 0.72 at U1/C6 (elsewhere >= 0.76).
* LED1 (battery side) reaches 0.10 into the insulator: cut a hole in the Kapton there.
* **Worst case (all tolerances against): 0.23 mm on the skin side.** Module and the 22 uF caps then touch the floor by up to
  0.18 mm after the reliefs: the board sits high on the rest pads, the light-barrier gap grows and the cell loses up to
  0.2 of its swell room. Do not force the top shell down: that loads the LGA module and MLCCs.
  A cell at +0.5 length / +0.2 thickness is 0.23 short at the corners: measure the cell before printing.

## Shell (resin, opaque; 0.8 mm)
* Split at z = 2.3 (widest section) with a straight lap inside the wall; glue with flexible epoxy. Not rated for water.
* Board: component (skin) side down on four pads (-4.7,4.5) (-4.7,-2.8) (2.9,-4.5) (0.6,2.6) and, 0.15 below it, the
  barrier ring; fill that 0.15 with black RTV.
* Optical: three floor openings (LEDs 2.3 x 4.3; photodiodes 2.0 x 6.7 each). Tape the outside, fill with clear UV resin,
  cure. The opaque bridges between them are the barrier. Keep clear resin off the photodiodes' neighbours.
* TMP117: a piece of Ø1.6 mm 316L rod (TIG filler rod), 0.8 long, goes through the floor at (-4.25, 0), flush on both faces,
  black epoxy. 0.30 above it is the TMP117: a dab of non-conductive thermal putty. 0.40 of floor to the photodiode opening,
  0.30 to the LED ring (27 Dec 2026; before, only resin and putty). Top: 1.2 mm status-LED window (fill clear).
* Motor: glue to the cell side in the board cut-out (0.15 below the cell, 0.45 above the floor); never rigidly to both.

## Contacts (316L stainless sheet; cut with the plate outlines in shell.py / assembly.step)
| Contact | Where (x, y) mm | Plate | Goes to |
|---|---|---|---|
| E1 skin ECG | skin face, x -12.6..-9.6, y +-2.8 | 0.2, flush in recess, tab through slot at (-11.8,-4.4) | pad E1 |
| E3 skin ECG | skin face, x 4.2..6.6, y +-3.5 (1.0 mm short of the antenna zone) | 0.2, tab at (5.2,-4.6) | pad E3 |
| E2 finger | top, x -9.0..-3.2, y +-2.0 | 0.3, 0.3 recess, tab through top wall | pad E2 |
| RST | top, x -2.55..-1.25 | 0.2, **0.5 recess** | pad TP9 (no resistor in the wire: it is on the board now) |
| Charge + | top, x -0.55..1.25 | 0.3 | J1 pad 1 (VBUS_POGO) |
| Charge - | top, x 2.75..4.55 | 0.3 | J1 pad 2 (GND) |

E1 and E3 are equal since 27 Dec 2026: 16.8 mm2 each (E3 was 13.4). parts.py had an old E1 outline; it now matches the case.

Solder the wire (36 AWG enamelled; solder stainless with stainless-steel flux, then clean) to each tab **before** gluing
the plate with epoxy; the epoxy fills the slot and is the seal. Leave 10 mm slack on the top-shell wires.
TP9 (Ø1.3) is under the cell, beside the motor hole: solder its wire flat and lead it out sideways.

## Charging safety
* Charge voltage exists only on the top "Charge +" plate. Skin plates connect only to the AFE inputs through their
  resistors/TVS. D3 (series Schottky, 20 V) keeps battery voltage off the plate and blocks a reversed supply; TVS1 is
  bidirectional, so -5 V does not conduct.
* Dock: USB 5 V -> 100 mA-hold PTC -> + pogo; USB GND -> - pogo. A short across the pogos trips the PTC.
  Do not dock the band wet: water from Charge + to E2 would feed up to about 0.2 mA into the AFE input clamp.
* On a wet wrist nothing is powered from outside, and RST only reacts to more than about 0.6 V, so sweat cannot reset
  the band (27 Dec 2026; before, RST was SHPHLD itself and sweat could). On the dock while wet, water between + and RST
  could reset it: dry it first.
* Antenna: every plate ends at x <= 6.6, keep-out starts at x = 7.6. The cell ends at 7.4. Geometric check only; no RF test.

## Dock (`exports/dock`)
Pebble goes in top first and snaps by two ridges per long side into the waist (flexing walls). A rib fits a 0.5 mm notch
in the antenna-end flange, so a reversed pebble stops about 1.5 mm short of the pogo pins (0.45 mm radial catch: also
paint a dot). Three 1.0 mm holes for pogo pins (press/glue ~0.9 mm barrels, tips 0.5-1 mm proud of the nest floor):
+ (0.35, 0), - (3.65, 0), RST (-1.9, 0). RST pogo -> push button -> **+5 V** (after the PTC; it was GND before 27 Dec 2026): **hold 12 s to power-cycle the band.**

## Assembly order
1. Glue plates into both shells with their wires, and the temperature rod. 2. Fill the optical openings. 3. Black RTV on the barrier ring, board in.
4. Solder skin-plate wires, motor, TP9, J1, E2. 5. Kapton (holed at LED1) on the battery side, cell, solder BT1 last.
6. Test on SWD pads, dock. 7. Glue the lap.

## Not verified
Printed fit and snap force, light leakage, resin skin safety, stainless solder joint, water resistance, ECG contact
quality with these small plates, RF with the case on a wrist, pogo pin part numbers, the outline itself.
