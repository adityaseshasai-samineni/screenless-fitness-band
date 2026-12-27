# Screenless band pod: mechanical concept

CAD: build123d 0.15 on Python 3.14 (venv in `.venv`). Run `.venv/bin/python pod.py`. Every dimension is a named parameter at the top of `pod.py`. Frame: X is the long axis (strap along X), Y is width, Z is up from the skin (z=0).

## Changelog
- **rev 7 (27 Dec 2026): dock drawn (`dock.py`), key notch added.** One lug (+X, +Y) has a 1.0 mm notch in its underside, x 19.9 to 21.2. COLLISIONS: none. See "Dock" below.
- **rev 6 (27 Dec 2026): bigger skin contacts. COLLISIONS: none.**
  - Back ECG contacts are now turned "mushrooms" with the head on the **skin side**: head Ø5.4 × 0.25 in a Ø5.5 recess, stem Ø3.2 up to z 0.95. Exposed steel **22.9 mm² each** (was 7.5), both equal. Centres (−12.1, ±6.8), was (−12.5, ±8.2): the larger head must stay 0.42 mm from the O-ring groove.
  - The board pads did not move, so the stem covers 3.1 mm² of each 6.8 mm² pad. Under the nPM1300 pocket 0.40 mm of cover is left over the head.
  - The inner flange is gone: the glue under the head now holds the contact against the spring/foam. Glue the whole underside of the head, that is also the seal.
  - Contact quality is not measured. The head edge must be rounded and flush.
- **rev 5 (27 Dec 2026), after the board fix round. COLLISIONS: none.**
  - Flash is now 0.8 mm: PCB to battery 2.25 → **2.0 mm**, tallest part under the cell is the radio module (**0.35 mm** clear, was 0.04 over the flash). Top wall back to **1.0 mm**. Height unchanged at 11.1.
  - **Open pogo holes replaced by three solid steel pins** (Ø1.1, inner flange Ø1.5, flush with the skin), epoxied: +5 V (9.5, 1.25), GND (9.5, −1.25), RESET (9.1, −3.1). The skin-side recess is gone, so the cover is full thickness there.
  - The pins need a dock with 3 spring contacts at those positions, keyed so it fits one way only, with a push button between +5 V and RESET. Dock not drawn yet.
- **rev 4 (27 Dec 2026): checked against the routed board** (`standard/fab/band.step` plus a body table for the parts without models). Changes below. Battery∩anything, parts∩shell/cover, contacts∩parts, antenna keep-out: 0 mm³.
  - **Board thickness set to 0.8 mm** in `band.kicad_pcb` (it said 1.6 mm, which would have made the pod 11.9 mm). Old board and fab files: `band-hw/kicad/work/bak/pre_mech_2026-12-27/`. **Order the PCB as 0.8 mm.** DRC: 0 violations before and after.
  - **SW1 is not to be fitted.** It is 2.5 mm tall and pressed from above; there is 2.25 mm above the board and the battery is over it. The side-wall hole is gone (`BUTTON_HOLE = False`). Lost: the long-press reset and button wake; ship mode still ends on the dock. A side-actuated switch of 2.2 mm or less would need a new footprint (not chosen: no datasheet here).
  - Top wall 1.0 → **0.75 mm**, giving 2.25 mm from PCB to battery at the same 11.1 mm. The flash (SOIC-8, 2.16 mm max + solder) is left **0.04 mm**. See open question 1.
  - Pockets in the cover under the taller skin-side parts (nPM1300, BMI270, TMP117, 0603 capacitors...); 0.65 mm of cover left at the thinnest.
  - The LED chamber wall was a **loose ring** (nothing held it). It now runs from the skin to the PCB through the window, with two bridges; the window is two clear pieces (`window_plate`, `window_led`), so no clear path for LED light runs under the wall.
  - Temperature slug ends at z 0.65 (its top collided with the TMP117). Back contact seats 5.2 → 4.6 mm (the flange would have touched the nPM1300).
  - **Strap lugs for 20 mm** printed on the shell: overall length 47.2 mm; the body stays 40 × 26 × 11.1.
- rev 7 (27 Dec 2026): outside corners squarer (radius 5.5 → 4.5, top edge 1.5 → 1.0). Before, the cavity corners left only 0.04 mm of wall and **broke through** in the top 0.2 mm, so the case would have leaked. The wall is now at least 0.9 mm there, and `pod.py` checks it on every run.
- rev 3: battery modelled as full rectangular pouch; cavity corner radius 4.3 → 1.5 mm (`CAV_R`).
- rev 2: 40 mm long, antenna keep-out, plastic pegs at +X.

## Outside dimensions
Body **40.0 × 26.0 × 11.1 mm**; **47.2 mm** long with the lugs. Plan corner radius 4.5, top-edge fillet 1.0, skin-edge fillet 0.6.

## Stack-up (Z, skin to top)
| Layer | mm | z range |
|---|---|---|
| Bottom cover (pockets down to 0.65) | 1.0 | 0 – 1.0 |
| Skin-side gap | 0.7 | 1.0 – 1.7 |
| PCB (0.8 mm) | 0.8 | 1.7 – 2.5 |
| PCB to battery (module 1.65, 0805 parts 1.5, flash 0.85) | 2.0 | 2.5 – 4.5 |
| LiPo 502030 (max) | 5.3 | 4.5 – 9.8 |
| Swell clearance | 0.3 | 9.8 – 10.1 |
| Top wall | 1.0 | 10.1 – 11.1 |
| **Total** | **11.1** | |

## Layout along X and antenna keep-out
Interior x = ±18.8. Battery 31.0 × 20.5 × 5.3 at x −18.6 … +12.4; module x −3.6 … 18.7; PCB x −17.6 … 13.2; **antenna strip x 13.2 … 18.7**, no PCB, metal or battery (keep-out |y| ≤ 8.75, full height; CAD check 0 mm³). 6.3 mm battery-free at the antenna end. No screws there: the +X corners are glued plastic pegs.

**Spring bars:** a steel spring bar at the +X lugs would lie 3.5 mm beyond the end of the antenna, across its whole width. Use a plastic pin or a sewn fabric loop at +X (steel is fine at −X), and measure RSSI either way.

The motor (Ø8 × 2.5) sits in the Ø8.4 PCB cut-out, z 1.1 – 3.6, glued to the cover.

## Sealing
- Face seal: O-ring groove in the cover top, 1.2 × 0.65, centreline half-extents 18.9 × 11.9, corner radius 11, length about 104 mm; 0.9 mm nitrile cord, cut and glued. The shell ledge (0.7 tall, 2.2 wide) presses on it and seats the PCB. No pocket reaches the groove (checked).
- Two M1.4 self-tapping screws (−X corners), glue pegs at +X: the squeeze at +X depends on the glue joint, test it.
- Contacts, 316L steel, epoxied. Back contacts (−12.1, ±6.8): Ø5.4 head on the skin side, Ø3.2 stem (rev 6). Top finger contact at (−8, 0): stepped, Ø5.0 × 0.35 flange in the Ø5.2 seat inside, Ø3.1 face through the Ø3.2 hole, 0.05 proud (0.6 mm of wall left around it). An earlier note said "Ø4 disc", which does not fit. Drawings: `cad/standard-metal-parts.png`. The board pads are **0.75 mm above the stems**: bridge with a spring or a piece of conductive foam about 2.5 × 2.5 mm, laid toward the board edge. It must not touch the nPM1300, 0.4 mm from the E3 stem.
- Skin temperature: copper slug at (0, 8), Ø3.0 shaft, Ø4.4 flange, ends at z 0.65; thin gap pad to the TMP117 (0.1 – 0.2 mm).
- Dock pins: three glued steel pins (rev 5). Pads are 0.75 mm above the flanges: bridge with a spring or conductive foam. GND and RESET flanges are 0.39 mm apart: **separate pieces of foam, must not touch**. The glue is the seal: leak-test an empty case.

## Optical window
- The through opening is 12 × 10 mm. Clear plates 0.6 mm thick sit flush in it: `window_plate` (frame, in a 12.8 × 10.8 pocket) and `window_led` (inside the chamber wall). Glue from the outside.
- The LED chamber wall (6.4 × 5.0 outer, 0.8 thick) runs from the skin to the PCB; bridges at −x and +y hold it (no photodiode there). LEDs are 0.28 mm inside it. Photodiodes are inside the window: PD1/PD2 by 0.25 mm, PD3/PD4 by only **0.05 mm** (their sensitive area is well inside). Use black or opaque resin.

## Dock (`dock.py`, `dock_wiring.py`)
- 52 × 32 × 33 mm, open at both ends so that the strap can hang. **Two spring clips instead of magnets**: the case has no room for magnets away from the antenna, and clips give the pins a sure pressure.
- Three round-tip spring pins at the `DOCK_PINS` positions, tips 1.3 mm proud. Button from +5 V (after the fuse) to RESET. Fuse 500 mA hold: a smaller one has more resistance and would eat into the voltage the charger needs.
- Key: turned round, the band hits a rib, stands 0.8 mm too high at that corner, and the pins touch no metal at all.
- Clips (cantilever estimate, E 2 GPa guessed): bend 0.75 mm, 4 N each, 0.7 % strain. The pins push up to 3 N and lift the band about 0.3 mm against the hooks; 1.0 mm of pin travel is left.
- Checked in the model: seated without overlap, free way down, held against lifting, at most 0.35 mm of side play, strap space, pins, button, lid.
- Print the body upright, lid side down. Layered PETG clips can split between layers: nylon (SLS/MJF) is the safer choice.

## Print notes
- SLA resin, with the screw bosses printed upright.
- Orient the cover skin-side down on supports placed outside the window and contact zones. Clear resin for the window plate only.
- Minimum wall is 1.0–1.2. Below it: top wall round the finger contact (0.6), cover under the window pocket (0.4) and under part pockets (0.65), over the E3 contact head (0.40), contact seats. Print a test piece first.
- Cure fully, and test-fit the O-ring cord on a printed cover before gluing anything.

## Open questions
1. 0.35 mm between the battery and the radio module, on the model: put Kapton over the board anyway and check with the real parts.
2. Dock: drawn, not printed or tried. Not sure: pin sizes (measure), clip feel and wear, 0.02 mm of margin between the worst-case tip position and the edge of a contact.
3. Antenna: no datasheet keep-out figure; measure range with battery, spring bars and a hand on the band.
4. Wiring of the top finger contact past the battery to pad E2 (flex or wire in the side gap, 1.5 mm): not designed.
5. Which wrist direction is X? The lugs assume the strap runs along X.
6. M1.4 head height against the 0.6 mm counterbore.
7. Lug strength in SLA resin (2.3 mm ears): test, or use tough resin.
8. Heights not from a datasheet drawing: chip passives, diodes, inductors (package maxima from memory or KiCad models), SW1 and the LED (KiCad model / estimate).

## Files
`pod.py`, `MECH.md`, `exports/`: `top_shell`, `bottom_cover`, `window_plate`, `window_led` (.step, .stl), `assembly.step` (case, KiCad board, parts, battery, motor), PNGs `view_shell_top`, `view_shell_inside`, `view_cover_inside`, `view_cover_skin`, `view_exploded`, `view_board_plan`, `view_section`.
`pod.py` reads `standard/fab/band.step` and `band_pos_all.csv`; re-run it after any board change and read the `COLLISIONS` line.
