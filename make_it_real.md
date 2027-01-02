# Make it real: everything both bands are made of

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

| Marked on the board | Qty | Part number or value | Size | What it is | Factory code (LCSC) |
|---|---|---|---|---|---|
| U1 | 1 | YJ-18039 | module | Radio module: processor and Bluetooth | **buy separately** |
| U2 | 1 | nPM1300-QEAA-R | QFN-32-1EP | Charger, power supply and battery gauge | C7466043 |
| U3 | 1 | ADPD4101BCBZR7 | WLCSP-33 | Light-sensor and ECG chip | **buy separately** |
| U4 | 1 | TPS61299DRLR | SOT-563 | Power supply for the green/red/infrared LEDs | **buy separately** |
| U5 | 1 | TMP117AIDRVR | WSON-6 | Skin temperature sensor | **buy separately** |
| U6 | 1 | BMI270 | LGA-14 | Motion sensor | C2836813 |
| U7 | 1 | W25Q128JWPIQ | WSON-8 | Memory for the logs | C2689660 |
| PD1, PD2, PD3, PD4 | 4 | SFH 2703 | SMD | Light sensor | C5174809 |
| D1, D2 | 2 | SFH 7016 | SMD | Green, red and infrared LEDs | C2900452 |
| D3, D4 | 2 | B5819W SL | SOD-123 | Blocks reversed dock power; Protects the motor switch | C8598 |
| LED1 | 1 | 19-237/R6GHBHC-A01/2T | SMD | Status light | C60105 |
| L1 | 1 | MPL2012S2R2MHT | 0805 | Coil for the power chip | C63167 |
| L2 | 1 | FTC160808S1R0MBCA | 0603 | Coil for the LED supply | C5832302 |
| Q1 | 1 | AO3414 | SOT-23 | Motor switch | C48850 |
| Q2 | 1 | 2N7002DW-7-F | SOT-363 | Cuts the LEDs while charging; dock reset | C83571 |
| TVS1 | 1 | SMF6.0A | SOD-123F | Static and surge protection, dock power | C178260 |
| TVS2, TVS3, TVS4, TVS5 | 4 | TPD1E05U06DPYR | 0402 | Static protection, ECG; Static protection, reset | C436349 |
| R1 | 1 | 0402WGF4702TCE | 0402 | Resistor 47k 1% | C25792 |
| R2 | 1 | NCP15XH103F03RC | 0402 | Thermistor (battery temperature) | C77131 |
| R3, R4, R7, R8 | 4 | 0402WGF2201TCE | 0402 | Resistor 2.2k | C25879 |
| R10 | 1 | 0402WGF2262TCE | 0402 | Resistor 22.6k 1% | C26960 |
| R11, R12, R13, R23, R26, R28 | 6 | 0402WGF1003TCE | 0402 | Resistor 100k | C25741 |
| R14, R16, R29, R30 | 4 | 0402WGF6803TCE | 0402 | Resistor 680k | C4131 |
| R15, R17, R18 | 3 | 0402WGF2492TCE | 0402 | Resistor 24.9k | C25874 |
| R19, R20, R21, R25 | 4 | 0402WGF1002TCE | 0402 | Resistor 10k | C25744 |
| R22 | 1 | 0402WGF1000TCE | 0402 | Resistor 100R | C25076 |
| R27 | 1 | 0402WGF1001TCE | 0402 | Resistor 1k | C11702 |
| C1, C2, C8, C9, C16, C17, C18, C22, C23 | 9 | CL05A105KA5NQNC | 0402 | Capacitor 1uF 10V | C52923 |
| C3, C4, C6, C12, C32 | 5 | CL21A106KAYNNNE | 0805 | Capacitor 10uF 25V | C15850 |
| C5 | 1 | CL10A225KO8NNNC | 0603 | Capacitor 2.2uF 16V | C23630 |
| C7, C10, C19, C20, C21, C28, C29, C30, C31 | 9 | CL05B104KO5NNNC | 0402 | Capacitor 100nF | C1525 |
| C11 | 1 | CL10A475KO8NNNC | 0603 | Capacitor 4.7uF | C19666 |
| C13, C14 | 2 | CL21A226MPQNNNE | 0805 | Capacitor 22uF 10V X5R | C29277 |
| C24, C25, C26, C95, C96, C97 | 6 | 0402CG101J500NT | 0402 | Capacitor 100pF C0G 50V | C1546 |
| C27 | 1 | 0402CG471J500NT | 0402 | Capacitor 470pF C0G | C75274 |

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

| Marked on the board | Qty | Part number or value | Size | What it is | Factory code (LCSC) |
|---|---|---|---|---|---|
| U1 | 1 | ISP2454-LX-JT | module | Radio module: processor and Bluetooth | **buy separately** |
| U2 | 1 | nPM1300-CAAA | WLCSP-35 | Charger, power supply and battery gauge | C25346894 |
| U3 | 1 | ADPD4101BCBZR7 | WLCSP-33 | Light-sensor and ECG chip | **buy separately** |
| U4 | 1 | TPS61299DRLR | SOT-563 | Power supply for the green/red/infrared LEDs | **buy separately** |
| U5 | 1 | TMP117AIDRVR | WSON-6 | Skin temperature sensor | **buy separately** |
| U6 | 1 | BMI270 | LGA-14 | Motion sensor | C2836813 |
| U7 | 1 | W25Q64JWUUIQ | USON-8 | Memory for the logs | C6604692 |
| PD1, PD2, PD3, PD4 | 4 | SFH2703 | SMD | Light sensor | C5174809 |
| D1 | 1 | SFH 7016 | SMD | Green, red and infrared LEDs | C2900452 |
| D2 | 1 | SFH 7016 | SMD | Green, red and infrared LEDs | C2900452 |
| D3 | 1 | PMEG2005AEL 0.5A (D_REV) | SOD-882 | Blocks reversed dock power | none in stock |
| D4 | 1 | PMEG2005AEL flyback | SOD-882 | Protects the motor switch | none in stock |
| LED1 | 1 | 19-237/R6GHBHC-A01/2T | SMD | Status light | C60105 |
| L1 | 1 | 2.2uH 0603 (Isat>=350mA, DCR<=400m) | 0603 | Coil for the power chip | to be picked |
| L2 | 1 | FTC160808S1R0MBCA 1uH Isat 3A | 0603 | Coil for the LED supply | C5832302 |
| Q1 | 1 | DMN2300UFB4-7B | X2-DFN1006-3 | Motor switch | C154728 |
| Q2, Q3 | 2 | DMN62D1LFB-7B | X2-DFN1006-3 | Cuts the LEDs while charging; Dock reset switch | 1 left on 27 Dec |
| TVS1 | 1 | TPD1E10B06DPYR (VBUS ESD) | 0402 | Static and surge protection, dock power | C48260 |
| TVS2, TVS3, TVS4 | 3 | TPD1E05U06DPYR | 0402 | Static protection, ECG | C436349 |
| TVS5 | 1 | TPD1E10B06DPYR (reset ESD) | 0402 | Static protection, reset | C48260 |
| R1 | 1 | 47k 1% | 0201 | Resistor 47k 1% | to be picked |
| R2 | 1 | NTC 10k 1% B3380 | 0402 | Thermistor (battery temperature) | to be picked |
| R3, R4, R5, R6 | 4 | 2.2k | 0201 | Resistor 2.2k | to be picked |
| R7 | 1 | 22.6k 1% (4.0V) | 0201 | Resistor 22.6k 1% | C423658 |
| R8, R18, R20, R22 | 4 | 100k | 0201 | Resistor 100k | to be picked |
| R9, R11, R23, R24 | 4 | 680k | 0201 | Resistor 680k | to be picked |
| R10, R12, R13 | 3 | 24.9k | 0201 | Resistor 24.9k | to be picked |
| R14, R15, R16, R19 | 4 | 10k | 0201 | Resistor 10k | to be picked |
| R17 | 1 | 100R | 0201 | Resistor 100R | to be picked |
| R21 | 1 | 1k | 0201 | Resistor 1k | to be picked |
| C1 | 1 | 1uF 16V | 0402 | Capacitor 1uF 16V | to be picked |
| C2 | 1 | 1uF 10V | 0201 | Capacitor 1uF 10V | to be picked |
| C3, C4, C12 | 3 | 10uF 10V | 0603 | Capacitor 10uF 10V | to be picked |
| C5 | 1 | 2.2uF 10V | 0402 | Capacitor 2.2uF 10V | to be picked |
| C6 | 1 | 10uF 6.3V | 0603 | Capacitor 10uF 6.3V | to be picked |
| C7, C10, C19, C20, C21, C34 | 6 | 100nF | 0201 | Capacitor 100nF | to be picked |
| C8, C9, C18 | 3 | 1uF 6.3V | 0201 | Capacitor 1uF 6.3V | to be picked |
| C11 | 1 | 4.7uF 6.3V | 0402 | Capacitor 4.7uF 6.3V | to be picked |
| C13, C14, C15 | 3 | 22uF 6.3V X5R (CVLED) | 0603 | Capacitor 22uF 6.3V X5R | to be picked |
| C16 | 1 | 1uF 6.3V (at D1) | 0201 | Capacitor 1uF 6.3V | to be picked |
| C17 | 1 | 1uF 6.3V (at D2) | 0201 | Capacitor 1uF 6.3V | to be picked |
| C22 | 1 | 1uF 6.3V (VREF) | 0201 | Capacitor 1uF 6.3V | to be picked |
| C23 | 1 | 1uF 6.3V (VC1) | 0201 | Capacitor 1uF 6.3V | to be picked |
| C24, C25, C26, C27, C28, C29 | 6 | 100pF C0G 50V | 0201 | Capacitor 100pF C0G 50V | to be picked |
| C30 | 1 | 470pF C0G 25V | 0201 | Capacitor 470pF C0G 25V | to be picked |
| C31 | 1 | 100nF (TMP117) | 0201 | Capacitor 100nF | to be picked |
| C32 | 1 | 100nF (BMI VDD) | 0201 | Capacitor 100nF | to be picked |
| C33 | 1 | 100nF (BMI VDDIO) | 0201 | Capacitor 100nF | to be picked |
| C35 | 1 | 10uF 10V (motor) | 0402 | Capacitor 10uF 10V | C6119763 |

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
