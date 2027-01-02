# Version A layout (kicad/band.kicad_pcb), 2026-12-27

**Radio module pads corrected on 27 Dec 2026** from the numbers printed in the maker's drawing (13.5 mm across the pads, 1.10 mm apart). Still check a real module on `standard/module-check/module_check_A4.pdf` before paying for boards: the drawing gives 5.5 + 16 mm for a 22.3 mm module, so one of its lengths is wrong.

30.8 x 22 mm, **4 layers** (F, In1 = GND plane, In2, B), outline and mechanical constraints unchanged (gen/layout_cfg.py).

![The four copper layers of the Standard board](images/copper_layers.png)

## Result (saved file, zones refilled)
- KiCad 10 DRC with schematic parity: 0 violations, 0 unconnected, 0 parity issues. ERC: 0 errors, 0 warnings.
- Pad-to-net against band.net: 323 pads, 0 missing, 0 mismatched (11 extra board nets are no-connect pads).
- 4 layers, 275 vias (266 x 0.30/0.15, 9 x 0.25/0.15), min track 0.095 mm.
- Fab files: kicad/fab/ (gerber zip, drill, BOM/CPL for the JLC-placed parts, STEP, renders). Previous fab and board: kicad/work/bak/.

## Audit rework (ECG coupling)
Signal nets rerouted with a 0.5 mm soft keep-away between ECG and digital/switching nets (scripts: work/audit/).
| | before | after |
|---|---|---|
| ECG/PD length with a digital net within 0.5 mm, same layer (work/coup.py, outside the AFE fan-out) | 57.2 mm | 2.5 mm |
| same, on an adjacent signal layer | 53.8 mm | 23.6 mm |
| smallest same-layer gap ECG_IN5..IN8 | 0.10 mm (IN6 to QSPI_IO0) | 0.47 mm for IN5, IN6 (IN8 0.86); **IN7 0.10 mm to USB_DP** (1.7 mm run) |
| ECG_IN6 beside / over QSPI | 6.4 / 1.8 mm | 0.7 mm at 0.50 gap / 0 |
| ECG_E2 (length; same; adjacent) | 47.9; 13.7; 15.8 mm | 53.6; 0; 4.1 mm |
| LO_E3 (same; adjacent) | 8.5; 2.3 mm | 0.1; 3.1 mm |
| LOM_E3 (same; adjacent) | 9.4; 10.0 mm | 0; 2.5 mm |

Known risks: ECG_IN7 runs beside USB_DP, which only goes to the optional USB test pads (idle unless a USB cable is soldered to them). ECG_E2 is long (54 mm) because of where the top contact and the AFE sit; it is separated, not shortened. PD1_A still has 1.5 mm beside SWCLK and 5.4 mm over I2CB/LED/SWCLK (SWD is idle in normal use). Only 2 GND stitching vias fit. Nothing was simulated or measured.
Silkscreen texts "BAND r0.1" and "SKIN", cut by the motor hole, were removed.

## Changes from the previous board
- ECG lead-off: each 47 pF is now two 100 pF C0G in series (C24+C95, C25+C96, C26+C97). C95 B side (-3.5, 9.8), C96 F side (12.2, -9.3), C97 B side (11.8, 1.1), pod coordinates. R19/R20 nudged 0.1 mm (courtyard overlap).
- All signal copper rerouted (own grid router, work/router/). The old routing broke the 0.2 mm via-hole-to-copper limit in 199 places because the project rule had been set to 0.15.

## Rules (band.kicad_pro, JLCPCB capability, 1 oz multilayer)
track/space 0.09 (net class 0.10), via drill 0.15, via pad >= 0.25, annular >= 0.05, hole-to-copper 0.2 (was 0.15, tightened), edge 0.2, hole-to-hole 0.25.
Via pad minimum lowered 0.30 -> 0.25 and annular 0.075 -> 0.05 for the via-in-pads.

## Before ordering (not verified / cost)
- **Via-in-pad under the ADPD4101 and nPM1300 pads needs epoxy-filled, capped vias. On 4 layers JLCPCB charges extra for this** (free by default only on 6+ layers). Get a quote; small vias (0.15 drill) can also carry a surcharge.
- Power tracks are narrower than in the first routing attempt: VBAT/VSYS/boost mostly 0.2 mm, LED drive and rails 0.15 mm (neck 0.1 near fine parts). Fine for the average currents; for the LED boost pulses check droop on the bench or widen by hand.
- GND stitching: see the last section; RF and EMC are untested.
- Footprint uncertainties in ../FOOTPRINTS.md still apply (check a real Holyiot module above all). Diode/TVS pads listed there as approximations are still approximations.
- Mechanical fit was not re-run in 3D for the three added 0402s.

## Firmware
No pin changes.

27 Dec 2026: D4 (motor flyback) was reversed in the schematic; fixed (cathode on VSYS), no copper change. DRC 0/0/0 after it. Order the board as 0.8 mm.

## Fix round, 27 Dec 2026 (this supersedes the counts and the coupling table above)
Schematic changes: ../DESIGN.md note at the top (LED cutoff Q2A/R25/R26, dock reset Q2B/J4/R27/R28/TP20, thin flash U7, SW1 and 14 test pads removed). Backup: kicad/work/bak/pre_fixround_2026-12-27/.
- KiCad: ERC 0; DRC 0 violations, 0 unconnected, 0 parity issues (zones refilled). Thickness 0.8 mm.
- Rerouted: QSPI, VBUS, I2CA, LED_G, MOTOR_G2, BMI_INT, TMP_ALERT, BOOST_EN, BTN_N. ECG, photodiode, LED-drive and supply tracks were not touched.
- ECG/PD length with a digital net within 0.5 mm: same layer **6.3 mm** (was 2.5), adjacent layer 26.9 mm (was 23.6). The increase is mostly I2CA_SDA beside ECG_E3 (3.0 mm, the driven electrode) and ECG_E2 (0.9 mm). IN5–IN8: 0.2 mm in total. The IN7/USB_DP run is gone. The first routing attempts had 20 mm and were rejected.
- C22, C29 and J1 ground pads now join the pour solidly (thermal spokes did not fit).
- Scripts: work/fixround.py (placement), work/fr/router_e.cpp (router that also respects fixed ECG tracks; set CW=3), work/gndvia.py, work/fr/last.py.


## Ground stitching, 27 Dec 2026 (later)
- 46 GND vias added (work/stitch.py): 35 beside the photodiode and ECG tracks, 11 elsewhere. GND vias 52 -> 98, all vias 320. Sensor track within 1.2 mm of a GND via: 48 % (was 26 %). GND copper 1136 mm2 (was 1056).
- DRC with schematic parity 0/0/0, every net one cluster (kicad-air/work/clusters.py), coupling unchanged (6.3 / 26.9 mm). No track or part moved. Backup: kicad/work/bak/band_before_stitch.kicad_pcb.
- The benefit is not measured. No isolation slot round the TMP117: not tried, because parts sit close round it, and readings are ignored while charging instead.

## Radio module pads corrected, 27 Dec 2026 (night)
- U1's pads now follow the maker's printed numbers. Pads 33-36 (unused P1.04, P1.06, P0.09, P0.10) are left out, because the ADPD4101's vias come up there. KiCad therefore reports 4 parity warnings "No pad found for pin 33-36": expected.
- J3 (programming pads) turned 180 degrees and moved 0.1 mm, because an alignment hole sat under pads 4 and 5. Its holes are still covered by the module on the other side, so the TC2030-NL plug may not seat; soldered wires or test pads are the fallback.
- About 30 nets rerouted. ERC 0; DRC 0 violations, 0 unconnected; every net one cluster; netlist unchanged; case COLLISIONS none. Vias 323 (314 x 0.30, 9 x 0.25). No part except J3 moved, so parts list and placement file are unchanged.
- Sensor tracks beside digital ones: same layer **4.1 mm** (was 6.3), neighbouring layer **18.0 mm** (was 26.9).
- 4 vias sit under the module's unused inner pads (38-55), under solder mask, as such vias did before.
- Scripts: `band-hw/kicad/work/mod/` (place.py, router_f.cpp, loop.sh, fin.sh, widen.py). Backup: `band-hw/kicad/work/bak/pre_module_2026-12-27/`.

## Power chip's unused output pin, 27 Dec 2026 (night)
- SW2 (pin 5) of the nPM1300 was tied to GND. Nordic's reference circuits (PS v1.1 Fig. 56, 57) leave it open when BUCK2 is unused. It did nothing while BUCK2 stays off (VSET2 is grounded), but turning BUCK2 on in software would have shorted VSYS to GND. Now unconnected.
- One short track removed.
- ERC 0; DRC 0 violations, 0 unconnected, the 4 expected parity warnings; every net one cluster. Parts list and placement file unchanged. Backup: `band-hw/kicad/work/bak/pre_sw2_2026-12-27/`.

## ECG resistors and infrared LED pins, 2 Jan 2027
- R14, R16: 499 k -> 680 k, same 0402 pads (fault current 8.2 uA at 5.5 V, was 11.1).
- New R29 (130.9, 95.4) and R30 (134.9, 95.4), 680 k 0402, skin side: LED3A and LED4A to GND, so an unlit infrared LED cannot lift the ADPD4101 pin above 3.6 V. Reasons: DESIGN.md, note at the top.
- Only added copper: 45 short track pieces and 4 vias. No older part, pad, track or via moved. Vias 327 (318 x 0.30, 9 x 0.25). Parts 85 (23 top, 62 bottom).
- ERC 0; DRC 0 violations, 0 unconnected, the 4 expected parity warnings (U1 pins 33-36); every net one cluster; same-layer coupling unchanged (4.1 mm), adjacent-layer 20.6 mm (was 18.0): the new LED4A track crosses PD1_A (1.2 mm) and LO_E3 (1.4 mm) one layer away; case COLLISIONS none.
- R30 was first placed at (140.4, 100.95). That put its GND pad on the dock contact pad J1.2, which DRC does not report because both are GND. Moved; the nearest pad of another part is now 0.86 mm away for both resistors.
- Scripts: `band-hw/work_audit/` (place2.py, route.py, addbleed.py, chk.sh). Backup: `band-hw/kicad/work/bak/pre_ecg_led_2027-01-02/`.
