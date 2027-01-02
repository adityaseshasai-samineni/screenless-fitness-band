# Putting the band together (written for a first-timer)

**Let the factory solder every small part. You do wires, glue and the battery.** Nothing here has been tried yet; expect small surprises.

## Which board
| | Standard (40 x 26 mm) | Air size (35 x 17 mm) |
|---|---|---|
| Wires you solder | 5 (2 battery, 2 motor, 1 finger contact) | 10 (also charge +/−, RESET, 2 skin contacts) |
| Pads | 1.4 to 2.6 mm | 0.9 to 1.3 mm, under a magnifier |
| Loading the program | Tag-Connect cable **if it seats** (the radio module covers its guide holes), otherwise 4 or 5 thin wires on 0.8 mm pads | temporary wires on 0.7 mm pads |
| Space inside | 0.35 mm above the parts | fractions of a mm, case may need sanding |
| Battery | easy to buy | none found that fits yet |

**Build the standard one first.**

## What to send the factory (when we decide to order)
- Standard: `standard/fab/band_gerber_jlc.zip`, `band_bom_full.csv`, `band_cpl_full.csv` (85 parts, both faces).
- Air: `air/fab/air_gerber_jlc.zip`, `air_bom_jlc.csv`, `air_cpl_jlc.csv` (85 parts).
- Tell them: board 0.8 mm thick, vias in pads filled and capped, two-sided assembly.
- Some parts are not in their stock (radio module, light-sensor chip, power chip and others: the empty "LCSC" cells). They must source them or you post them.
- They show a preview picture before building. **Do not approve it before we have compared every chip's pin-1 corner with `fab/*_top.png` and `*_bottom.png`.** Rotation mistakes are common.
- The full-assembly price has not been quoted.

## Tools
Fine-tip temperature-controlled iron (about 320 °C), thin leaded solder, flux pen, tweezers, multimeter, Kapton tape, thin stranded wire (30 AWG), two-part epoxy, magnifier. Practise on a scrap board first: 20 joints is enough.

## Standard board, step by step
Picture: `standard/images/wiring_map.png`. Do the battery **last**.
1. **Check the bare board.** Multimeter on beep: battery + to battery −, and dock + to dock GND, must not beep continuously.
2. **Load the program and test on 5 V**, before anything is glued and with no battery. A bare board does not fit the dock: clip two temporary wires from the dock's +5 V and GND pins to the board's dock + and − pads.
3. **Glue the metal parts into the case**: 2 skin contacts (wide head on the skin side, glue under the whole head), 3 dock pins, temperature slug, finger contact. Let the epoxy cure a full day.
4. **Leak test the empty case**: tissue inside, closed, 30 minutes under water. Dry tissue = go on.
5. **Solder the motor wires** (either way round) and the finger-contact wire.
6. **Foam or springs** between board and skin contacts / dock pins. No soldering. At the skin contacts use pieces of about 2.5 × 2.5 mm, placed toward the board edge, not touching any chip. Three separate pieces at the dock pins: they must not touch each other.
7. **Cover the whole battery side of the board with Kapton**, except the battery pads.
8. **Battery.** Red to the pad marked **+**, black to the other. Solder one wire completely and tape it before you bare the second. Never let the two bare ends touch.
9. Hold the open cover with the board in it on the dock pins by hand and check it starts. Then close the case.

## The dock (standard band)
Pictures: `dock/dock_wiring.png`, `view_dock.png`. **Build it before the band**, so you can test with it.

**You need:** printed `dock_body`, `dock_lid` and `dock_gauge` (nylon, or PETG; not brittle resin, the two clips must bend), 3 spring test pins "P75" with a **round** tip and the softest spring (1 N), one 6 × 6 × 7 mm push button with wire legs, one resettable fuse 500 mA hold, an old USB-A cable, 4 screws M2 × 8 self-tapping, thin wire, heat-shrink, epoxy.

**Measure your pins before printing.** The model assumes 1.02 mm barrel and 16.5 mm length; sellers differ. Change `PIN_BARREL_D`, `PIN_HOLE` and `PIN_LEN` at the top of `case/dock.py` and run it again.

1. Push the 3 pins in from above, tips up. Lay the **gauge** (recess down) on the seat over the pins, push the pins up from below until they stop at it without compressing. All tips now stand 1.3 mm up. Glue them from below. Keep glue off the moving tips.
2. Cut the USB cable. Check with the multimeter which wires are +5 V and GND: the colours are not always right. Cut the other wires back and insulate them. **Unplug it.**
3. Pull the cable through the back wall and put a cable tie tight round it inside, so it cannot be pulled out.
4. Glue the button in from inside, stem through the front wall. Use two legs that beep **only while it is pressed**.
5. Solder as in the wiring picture (**dock upside down**): cable + → fuse → +5 V pin; also from after the fuse → button → RESET pin; cable GND → GND pin. Heat-shrink on every joint.
6. **Check before the band ever touches it.** Unplugged: no beep between any two pins; +5 V to RESET beeps only with the button pressed. Plugged in: +5 V to GND reads about +5 V, not −5 V.
7. Screw on the lid.

**Use:** open the strap, let its ends hang down, press the band in until both clips click. It fits one way only. To take it out, bend a clip outward. Dry the band first. Unplug the dock when metal things lie near: the pins carry 5 V.

## Battery rules
- Never cut both wires at once, and never bend, press or heat the pouch.
- If it swells, gets hot or smells: outside, on concrete or sand, away from people.
- The first charge is supervised, on a plate, never in bed or on the wrist.

## If it does not start
Put it on the dock and hold the dock button for 12 seconds. That restarts it completely.

## Air board
Picture: `air/images/wiring_map.png`; order of work in `case/air/MECH.md`. Same rules. The RESET wire goes to the round pad beside the motor hole.
