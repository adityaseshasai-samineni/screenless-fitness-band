# Order list, both bands (27 Dec 2026)

Every component in one list, with the files for each maker: [make_it_real.md](make_it_real.md).

**Radio module pads corrected on 27 Dec 2026** from the numbers printed in the maker's drawing (13.5 mm across the pads, 1.10 mm apart). Still check a real module on `standard/module-check/module_check_A4.pdf` before paying for boards: the drawing gives 5.5 + 16 mm for a 22.3 mm module, so one of its lengths is wrong.

**Do not order yet: see "Before ordering".** Nothing has been built or tested. Stock was read from the JLCPCB parts search on 27 Dec 2026 unless a line says 22 Dec.

## Before ordering
| | Standard | Air |
|---|---|---|
| Must do | Measure a real YJ-18039 module (pad spacing) against a paper print of the board | Find a battery: at most 3.0 x 10 x 20 mm with protection board, charging at 32 mA allowed |
| Must do | (Done 27 Dec) Motor corrected to 8 mm: Vybronics VC0825B002F | (Done 27 Dec) ISP2454 pads checked against the numbers in the maker's datasheet, all within 0.03 mm |
| Must do | Written factory quote with filled and capped vias | Same, 6 layers |
| Must do | Print the case and try the parts in it | Print `snap_dummy` and the case; the tolerances are up to 0.23 mm short |
| Must do | Check chip rotation in the factory preview | Same, and pick codes for all small parts |

# Standard band

## 1. Chips the factory does not have (buy, or ask it to source them)
| Part | Per board | Where |
|---|---|---|
| ADPD4101BCBZR7, light sensor and ECG chip | 1 | DigiKey India, 705 in stock, Rs 1,879 for one (22 Dec) |
| Holyiot YJ-18039, radio module | 1 | Hubtronics, 5 in stock, Rs 870 |
| TMP117AIDRVR, skin temperature | 1 | LionCircuits, about Rs 239 (22 Dec) |
| TPS61299DRLR, LED supply | 1 | LionCircuits, 5 in stock, about Rs 515 (22 Dec) |

## 2. Parts the factory solders (85 per board)
| Part | Per board | Marked | Factory code |
|---|---|---|---|
| CL05A105KA5NQNC | 9 | C1, C2, C8, C9, C16, C17, C18, C22, C23 | C52923 |
| CL10A225KO8NNNC | 1 | C5 | C23630 |
| CL05B104KO5NNNC | 9 | C7, C10, C19, C20, C21, C28, C29, C30, C31 | C1525 |
| CL10A475KO8NNNC | 1 | C11 | C19666 |
| 0402CG101J500NT | 6 | C24, C25, C26, C95, C97, C96 | C1546 |
| 0402CG471J500NT | 1 | C27 | C75274 |
| SFH 7016 | 2 | D1, D2 | C2900452 |
| SFH 2703 | 4 | PD1, PD2, PD3, PD4 | C5174809 |
| 0402WGF4702TCE | 1 | R1 | C25792 |
| NCP15XH103F03RC | 1 | R2 | C77131 |
| 0402WGF2201TCE | 4 | R3, R4, R7, R8 | C25879 |
| 0402WGF2262TCE | 1 | R10 | C26960 |
| 0402WGF1003TCE | 6 | R11, R12, R13, R23, R26, R28 | C25741 |
| 0402WGF6803TCE | 4 | R14, R16, R29, R30 | C4131 |
| 0402WGF2492TCE | 3 | R15, R17, R18 | C25874 |
| 0402WGF1002TCE | 4 | R21, R25, R19, R20 | C25744 |
| 0402WGF1000TCE | 1 | R22 | C25076 |
| 0402WGF1001TCE | 1 | R27 | C11702 |
| TPD1E05U06DPYR | 4 | TVS2, TVS3, TVS4, TVS5 | C436349 |
| nPM1300-QEAA-R | 1 | U2 | C7466043 |
| ADPD4101BCBZR7 | 1 | U3 | **not in their stock, see above** |
| TMP117AIDRVR | 1 | U5 | **not in their stock, see above** |
| BMI270 | 1 | U6 | C2836813 |
| CL21A106KAYNNNE | 5 | C3, C4, C6, C12, C32 | C15850 |
| CL21A226MPQNNNE | 2 | C13, C14 | C29277 |
| B5819W SL | 2 | D3, D4 | C8598 |
| MPL2012S2R2MHT | 1 | L1 | C63167 |
| FTC160808S1R0MBCA | 1 | L2 | C5832302 |
| 19-237/R6GHBHC-A01/2T | 1 | LED1 | C60105 |
| AO3414 | 1 | Q1 | C48850 |
| 2N7002DW | 1 | Q2 | C83571 |
| SMF6.0A | 1 | TVS1 | C178260 |
| YJ-18039 | 1 | U1 | **not in their stock, see above** |
| TPS61299DRLR | 1 | U4 | **not in their stock, see above** |
| W25Q128JWPIQ | 1 | U7 | C2689660 |

## 3. Parts you add by hand
| Part | Qty |
|---|---|
| LiPo 502030, 250 mAh, with protection board and wires (Probots 502030P, Rs 126 on 22 Dec). Measure it: listed 32 mm long, the case model uses 31 | 1 |
| Coin vibration motor, 8 x 2.5 mm, 3 V: Vybronics VC0825B002F (DigiKey India, 318 in stock, Rs 334) | 1 |
| Nitrile O-ring cord 0.9 mm | 110 mm |
| Self-tapping screw M1.4, short | 2 |
| Conductive foam or small springs (contacts to board) | 6 |
| Thin thermal gap pad, 0.1 to 0.2 mm | 1 |
| 20 mm strap; at the antenna end a plastic pin or fabric loop, not a steel spring bar | 1 |
| Epoxy, Kapton tape, 30 AWG wire | some |

## 4. Custom-made
| Part | Qty | File or size |
|---|---|---|
| Circuit board, 4 layers, 0.8 mm, filled and capped vias, assembled | 1 | `standard/fab/` |
| Top shell, opaque resin | 1 | `case/print/top_shell.stl` |
| Bottom cover, black or opaque resin | 1 | `bottom_cover.stl` |
| Two window pieces, clear resin | 1 + 1 | `window_plate.stl`, `window_led.stl` |
| Skin contacts, 316L steel, turned: head 5.4 x 0.25 mm, stem 3.2 mm | 2 | `case/MECH.md`, "Sealing" |
| Finger contact, 316L steel, turned: flange 5.0 x 0.35 mm, face 3.1 mm, 1.0 mm high (the "4 mm disc" in older versions does not fit) | 1 | same |
| Dock pins, steel, 1.1 mm with 1.5 mm flange | 3 | same |
| Copper temperature slug, 3.0 mm with 4.4 mm flange | 1 | same |
| Dock body, lid, gauge (nylon or PETG) | 1 each | `dock_body.stl`, `dock_lid.stl`, `dock_gauge.stl` |

Workshop drawings: [standard-metal-parts.png](cad/standard-metal-parts.png), 3D files in [cad/metal](cad/metal/).

## 5. Dock parts
P75 spring pins with round tip and softest spring x 3 (buy 10), 6 x 6 x 7 mm push button, resettable fuse 500 mA hold, old USB-A cable, M2 x 8 self-tapping screws x 4, cable tie, heat-shrink.

# Air size (on hold: no battery)

## 1. Chips the factory does not have
ADPD4101BCBZR7, TMP117AIDRVR and TPS61299DRLR as above, and the **ISP2454-LX-JT** radio module (about EUR 7-9, no Indian seller checked).

## 2. Parts the factory solders (85 per board)
| Part | Per board | Marked | Factory code |
|---|---|---|---|
| 1uF 16V | 1 | C1 | to be picked |
| 4.7uF 6.3V | 1 | C11 | to be picked |
| 22uF 6.3V X5R (CVLED) | 3 | C13, C14, C15 | to be picked |
| 1uF 6.3V (at D1) | 1 | C16 | to be picked |
| 1uF 6.3V (at D2) | 1 | C17 | to be picked |
| 1uF 10V | 1 | C2 | to be picked |
| 1uF 6.3V (VREF) | 1 | C22 | to be picked |
| 1uF 6.3V (VC1) | 1 | C23 | to be picked |
| 100pF C0G 50V | 6 | C24, C25, C26, C27, C28, C29 | to be picked |
| 10uF 10V | 3 | C3, C4, C12 | to be picked |
| 470pF C0G 25V | 1 | C30 | to be picked |
| 100nF (TMP117) | 1 | C31 | to be picked |
| 100nF (BMI VDD) | 1 | C32 | to be picked |
| 100nF (BMI VDDIO) | 1 | C33 | to be picked |
| 10uF 10V (motor) | 1 | C35 | C6119763 |
| 2.2uF 10V | 1 | C5 | to be picked |
| 10uF 6.3V | 1 | C6 | to be picked |
| 100nF | 6 | C7, C10, C19, C20, C21, C34 | to be picked |
| 1uF 6.3V | 3 | C8, C9, C18 | to be picked |
| SFH 7016 #1 | 1 | D1 | C2900452 |
| SFH 7016 #2 | 1 | D2 | C2900452 |
| PMEG2005AEL 0.5A (D_REV) | 1 | D3 | **0 in stock**; substitute to be checked |
| PMEG2005AEL flyback | 1 | D4 | **0 in stock**; substitute to be checked |
| 2.2uH 0603 (Isat>=350mA, DCR<=400m) | 1 | L1 | to be picked |
| FTC160808S1R0MBCA 1uH Isat 3A | 1 | L2 | C5832302 |
| 19-237/R6GHBHC-A01/2T | 1 | LED1 | C60105 |
| SFH2703 | 4 | PD1, PD2, PD3, PD4 | C5174809 |
| DMN2300UFB4-7B | 1 | Q1 | C154728 |
| DMN62D1LFB-7B | 2 | Q3, Q2 | **1 left**; C28646337 is another maker's version, to be checked |
| 47k 1% | 1 | R1 | to be picked |
| 24.9k | 3 | R10, R12, R13 | to be picked |
| 100R | 1 | R17 | to be picked |
| 10k | 4 | R19, R14, R15, R16 | to be picked |
| NTC 10k 1% B3380 | 1 | R2 | to be picked |
| 1k | 1 | R21 | to be picked |
| 100k | 4 | R22, R8, R20, R18 | to be picked |
| 2.2k | 4 | R3, R4, R5, R6 | to be picked |
| 22.6k 1% (4.0V) | 1 | R7 | C423658 |
| 680k 1% | 4 | R9, R11, R23, R24 | to be picked |
| TPD1E10B06DPYR (VBUS ESD) | 1 | TVS1 | C48260 |
| TPD1E05U06DPYR | 3 | TVS2, TVS3, TVS4 | C436349 |
| TPD1E10B06DPYR (reset ESD) | 1 | TVS5 | C48260 |
| ISP2454-LX-JT | 1 | U1 | **not in their stock, see above** |
| nPM1300-CAAA | 1 | U2 | C25346894 (only 26 left) |
| ADPD4101BCBZR7 | 1 | U3 | **not in their stock, see above** |
| TPS61299DRLR | 1 | U4 | **not in their stock, see above** |
| TMP117AIDRVR | 1 | U5 | **not in their stock, see above** |
| BMI270 | 1 | U6 | C2836813 |
| W25Q64JWUUIQ | 1 | U7 | C6604692 |

## 3. Parts you add by hand
| Part | Qty |
|---|---|
| Battery: candidate **KP 301020, 45 mAh** (Zbotic, about Rs 79, not verified: their page blocks automated reading). Ask the seller for the length **with** its protection board (our space is 20 mm, the board often adds 1.5 to 2 mm) and the highest charging current (32 mA needed) | 1 |
| Coin motor 7 mm, LCM0720A3134F (C2895081, 8,851 in stock) | 1 |
| 316L rod 1.6 mm (TIG filler rod), 0.8 mm long | 1 |
| Clear UV resin, black RTV silicone, thermal putty, flexible epoxy, Kapton | some |
| 36 AWG enamelled wire, stainless-steel flux | some |
| Strap (not designed yet) | 1 |

## 4. Custom-made
| Part | Qty | File |
|---|---|---|
| Circuit board, 6 layers, 0.8 mm, filled and capped vias, assembled | 1 | `air/fab/` |
| Snap dummy (print first), bottom shell, top shell, dock | 1 each | `case/air/print/` |
| Cut 316L plates: E1, E3, RST 0.2 mm; E2, Charge +, Charge - 0.3 mm | 6 | `cad/metal/air_plate_*.dxf` |

## 5. Dock parts
Pogo pins with about 0.9 mm barrel x 3, push button, resettable fuse 100 mA hold, USB cable.

# Tools for both
Programmer for the chip (standard: a Raspberry Pi Pico as debug probe should do; Air: choose one that supports nRF54L15), Tag-Connect TC2030-NL cable or temporary wires, soldering iron, multimeter, magnifier.

# Indian board makers (their own pages, 27 Dec 2026)
Neither can make the standard bare board by its published limits. The board needs 0.095 mm track, 0.15 mm drill and 0.25 to 0.30 mm via pads.

| Maker | Smallest track | Smallest drill or via | Good for |
|---|---|---|---|
| Lion Circuits | 0.10 mm (paid option) | 0.20 mm drill | assembly: both sides, X-ray, no minimum, accepts your parts |
| PCB Power | 0.09 mm (0.5 oz copper) | 0.40 mm via pad | assembly: both sides, X-ray, no minimum |

Possible split: bare boards from JLCPCB, soldering in India. Ask first whether they place a 0.4 mm pitch WLCSP on customer boards; neither page says.
