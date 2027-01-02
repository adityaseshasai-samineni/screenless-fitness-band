"""Writes ../make_it_real.md: every component of both bands. The board tables come from the factory files. Run: python cad/make_it_real.py"""
import os, boards
S, ns = boards.tables("standard"); A, na = boards.tables("air"); assert ns == na == 85
T = f"""# Make it real: everything both bands are made of

Every component, where it goes, and which file to hand to which maker. Written 27 December 2026.

> **Do not order yet.** Nothing here has been built or tested.
> - **Standard band:** first put a real YJ-18039 radio module on the [paper print](standard/module-check/module_check_A4.pdf). The maker's own drawing contradicts itself on one length.
> - **Air:** on hold. No battery has been found that fits.
>
> Build the Standard band first. Prices and stock are from 22 to 27 December 2026 and change often.

**See it first:** [interactive 3D model](https://adityaseshasai-samineni.github.io/screenless-fitness-band/#explore) · [Standard, every layer](cad/standard-exploded.png) · [Air, every layer](cad/air-exploded.png)

- [Files for each maker](#files-for-each-maker)
- [Standard band](#standard-band): [board](#1-parts-on-the-board-85) · [added by hand](#2-parts-you-add-by-hand) · [made to order](#3-parts-made-to-order) · [dock](#4-charging-dock)
- [Air](#air-on-hold): [board](#1-parts-on-the-air-board-85) · [added by hand](#2-parts-you-add-by-hand-air) · [made to order](#3-parts-made-to-order-air) · [dock](#4-charging-dock-air)
- [Tools](#tools) · [What is not finished](#what-is-not-finished)

## Files for each maker

| Who | Standard | Air |
|---|---|---|
| Board factory | [standard/quote](standard/quote/): Gerbers, parts, positions, [specification](standard/quote/4_board_spec.md) | [air/fab](air/fab/), [specification](air/fab/board_spec.md) |
| 3D printer or print shop | [case/print](case/print/) (STL to print, STEP to edit) | [case/air/print](case/air/print/) |
| Metal workshop | [drawing](cad/standard-metal-parts.png), [PDF, page 2](cad/standard-case-and-assembly.pdf), 3D files in [cad/metal](cad/metal/) | [drawing](cad/air-case-sizes.png), flat outlines (`air_plate_*.dxf`) in [cad/metal](cad/metal/) |
| You, for the docks | [contacts and spring pins](cad/standard-charging.png), [wiring](dock/dock_wiring.png) | [contacts and spring pins](cad/air-charging.png) |
| You, for checking | [sizes](cad/standard-case-sizes.png), [full 3D assembly](cad/standard-assembly.step), [dock 3D](cad/standard-dock-assembly.step) | [sizes](cad/air-case-sizes.png), [full 3D assembly](cad/air-assembly.step) |
| You, for finding parts | board maps: [battery side](cad/standard-board-battery-side.png), [skin side](cad/standard-board-skin-side.png), [PDF](cad/standard-board-components.pdf) | board maps: [battery side](cad/air-board-battery-side.png), [skin side](cad/air-board-skin-side.png), [PDF](cad/air-board-components.pdf) |
| You, for programming | [firmware](firmware/README.md): source and build commands. No ready-made file, because it has never run on a chip | same |

Step-by-step building guide: [ASSEMBLY.md](ASSEMBLY.md). Stock, prices and board makers: [ORDER_LIST.md](ORDER_LIST.md).

# Standard band

40 x 26 x 11.1 mm, 47.2 mm long with the strap lugs.

## 1. Parts on the board (85)

The factory solders all of these. "Buy separately" means JLCPCB did not stock it: buy it and send it to them, or ask them to source it.

{S}

**Buy separately**

| Part | What it is | Qty | Seen at |
|---|---|---|---|
| ADPD4101BCBZR7 | Light-sensor and ECG chip | 1 | DigiKey India, Rs 1,879 (22 Dec) |
| Holyiot YJ-18039 | Radio module | 1 | Hubtronics, Rs 870 |
| TPS61299DRLR | LED power supply | 1 | LionCircuits, about Rs 515 (22 Dec) |
| TMP117AIDRVR | Skin temperature sensor | 1 | LionCircuits, about Rs 239 (22 Dec) |

Leave empty: C15, R5, R6, R9.

## 2. Parts you add by hand

| Part | Qty | Where it goes |
|---|---|---|
| LiPo battery 502030, 250 mAh, with protection board and wires (Probots 502030P, Rs 126 on 22 Dec) | 1 | Above the board. The space is 31 x 20.5 x 5.3 mm; the shop lists it as 32 mm long, so measure it |
| Vibration motor 8 x 2.5 mm, Vybronics VC0825B002F (DigiKey India, Rs 334) | 1 | In the round hole in the board |
| Nitrile cord, 0.9 mm | 110 mm | Seal, in the groove of the bottom cover |
| Self-tapping screw M1.4, short | 2 | Battery end only. The antenna end uses plastic pegs |
| Conductive foam or small springs | 6 | Between the metal contacts and the board |
| Thermal gap pad, 0.1 to 0.2 mm | 1 | Between the copper slug and U5 |
| 20 mm strap | 1 | On the lugs. Plastic pin or fabric loop at the antenna end, no steel bar there |
| Epoxy, Kapton tape, 30 AWG wire | some | |

## 3. Parts made to order

| Part | Qty | Material | File |
|---|---|---|---|
| Circuit board, 4 layers, 0.8 mm, filled and capped vias, assembled | 1 | FR-4 | [standard/quote](standard/quote/) |
| Top shell | 1 | opaque resin | `case/print/top_shell.stl` |
| Bottom cover | 1 | black or opaque resin | `case/print/bottom_cover.stl` |
| Window plate, window over the LEDs | 1 + 1 | clear resin | `window_plate.stl`, `window_led.stl` |
| Skin contact: 5.4 mm head, 3.2 mm stem, 0.95 mm high | 2 | 316L steel | `cad/metal/skin_contact.step` |
| Finger contact: 5.0 mm flange, 3.1 mm face, 1.0 mm high | 1 | 316L steel | `cad/metal/finger_contact.step` |
| Dock pin: 1.1 mm shaft, 1.5 mm flange, 0.95 mm high | 3 | 316L steel | `cad/metal/dock_pin.step` |
| Temperature slug: 3.0 mm shaft, 4.4 mm flange, 0.65 mm high | 1 | copper, plated | `cad/metal/temperature_slug.step` |

## 4. Charging dock

| Part | Qty |
|---|---|
| Dock body, lid and gauge, printed in nylon or PETG (`case/print/dock_*.stl`) | 1 each |
| P75 spring pin, round tip, softest spring | 3 (buy 10) |
| Push button, 6 x 6 x 7 mm | 1 |
| Resettable fuse, 500 mA hold | 1 |
| Old USB-A cable | 1 |
| Self-tapping screw M2 x 8 | 4 |
| Cable tie, heat-shrink | 1, some |

# Air (on hold)

34.8 x 16.5 x 8.3 mm.

## 1. Parts on the Air board (85)

"To be picked" means the value is fixed but no exact factory part has been chosen yet.

{A}

Buy separately: the same ADPD4101, TPS61299 and TMP117 as the Standard band, and the **ISP2454-LX-JT** radio module (about EUR 7 to 9; no Indian seller checked). D3, D4 and Q2/Q3 need substitutes, because stock was zero or one.

## 2. Parts you add by hand, Air

| Part | Qty | Where it goes |
|---|---|---|
| **LiPo battery, at most 3.0 x 10 x 20 mm including its protection board, allowed to charge at 32 mA** | 1 | Above the board. **Not found yet** |
| Vibration motor 7 mm, LCM0720A3134F (C2895081) | 1 | In the round hole in the board |
| 316L rod, 1.6 mm, cut 0.8 mm long | 1 | Through the bottom shell, under U5 |
| 36 AWG enamelled wire, flux for stainless steel | some | From the six plates to the board |
| Clear UV resin | some | Fills the light openings |
| Black RTV silicone, thermal putty, flexible epoxy, Kapton tape | some | |

## 3. Parts made to order, Air

| Part | Qty | Material | File |
|---|---|---|---|
| Circuit board, 6 layers, 0.8 mm, filled and capped vias, assembled | 1 | FR-4 | [air/fab](air/fab/) |
| Snap dummy: print and try this first | 1 | resin | `case/air/print/snap_dummy.stl` |
| Bottom shell, top shell | 1 + 1 | opaque resin | `shell_bottom.stl`, `shell_top.stl` |
| Skin plates E1 (2.9 x 5.5) and E3 (2.3 x 6.9), 0.2 mm thick | 1 + 1 | 316L sheet | `air_plate_E1.dxf`, `air_plate_E3.dxf` |
| Finger plate E2 (5.7 x 3.9), 0.3 mm thick | 1 | 316L sheet | `air_plate_E2.dxf` |
| Charge plates + and - (1.7 x 2.3), 0.3 mm thick | 2 | 316L sheet | `air_plate_VBUS.dxf`, `air_plate_GND.dxf` |
| Reset plate (1.2 x 1.5), 0.2 mm thick | 1 | 316L sheet | `air_plate_RST.dxf` |
| Strap | 1 | | not designed yet |

## 4. Charging dock, Air

Printed dock (`case/air/print/dock.stl`), 3 spring pins with a barrel of about 0.9 mm, a push button, a resettable fuse (100 mA hold) and a USB cable.

# Tools

- Raspberry Pi Pico as a debug probe (Standard). For the Air, a probe that supports the nRF54L15.
- Tag-Connect TC2030-NL cable, or temporary wires
- Soldering iron, multimeter, magnifier

# What is not finished

- Nothing has been ordered, printed, soldered or tested, and the firmware has never run on a real chip.
- **Standard:** the wire from the finger contact past the battery is not designed in detail. The radio module still has to be measured.
- **Standard:** its status light (LED1) sits under the battery in a closed case, so you cannot see it. It needs a small window or light pipe, or the band has to signal by vibration only.
- **Air dock:** the shape and the three pin holes are drawn. The exact spring pins, the button and the cable outlet are not chosen.
- **Air:** no battery, no strap, no solder tabs on the metal plates, and many small parts still to be picked. Two small spots in its case are very thin (about 0.1 mm beside the finger-contact slot, 0.05 mm at the dock notch); the glue has to seal the first, and the second may chip.
- This is a hobby design, not a medical device.
"""
open(os.path.join(boards.ROOT, "make_it_real.md"), "w").write(T); print("make_it_real.md written:", ns, "+", na, "board parts")
