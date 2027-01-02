# Version B layout: Air size (air.kicad_pcb), 2026-12-27

Board 28.8 x 14.0 x 0.8 mm (corner R 6, 7.3 mm motor hole), for the 34.8 x 16.5 x 8.3 mm pebble in band-mech/AIR_SIZE_STUDY.md.

## Stack (6 layers)
![The six copper layers of the Air board](images/copper_layers.png)

F (battery side) / In1 GND plane / In2 signal / In3 signal / In4 signal + GND fill / B (skin side). GND pours on all signal layers, stitching vias.
All vias are through vias 0.25 pad / 0.15 drill. Via-in-pad under U1, U2, U3: **order epoxy-filled and capped vias** (JLCPCB default on 6 layers).

## Rules (air.kicad_pro; JLCPCB capability read 2026-12-27)
track/space 0.09, via 0.25/0.15, hole-to-copper 0.2, hole-to-hole 0.2, edge 0.2. Courtyards were tightened to pads + 0.075 mm (our placement choice, not a fab rule: confirm with the assembler).

## Check results
See the end of this file (filled from the final file).

## Mechanical
- Skin side: ISP2454 (antenna end), LEDs, photodiodes, TMP117, BMI270, ECG wire pads E1/E3, some passives. Limit 1.0 mm. **The 1.0 mm module uses the whole allowance: no margin.**
- Battery side: PMIC, AFE, flash, boost, charge pads J1, battery pads, motor pads, E2, test pads. Under the battery only parts <= 0.6 mm.
- Battery: at most 3.0 x 10 x 20 mm including protection (band-mech/air/MECH.md: 21 long does not fit 0.8 walls). No cell has been sourced.
- The shell model is traced from photos (+-0.2 mm). No 3D fit check was run; ECG/charge contacts through the case are not designed.
- ADPD/nPM1300 are WLCSP: cover from light.
- Moved after routing: C12, U4, L2, C15, R7, C8, L1, C6 (the NUDGE list in gen/build_board.py).

## No button
SHPHLD goes only to test pad TP1. nPM1300 leaves ship mode when VBUS appears (put it on the charger) or SHPHLD is pulled low (short TP1 to GND with the case open). Recovery without opening (27 Dec): a third dock contact is wired to TP1; SHPHLD held low > 10 s power-cycles the nPM1300 (PS p.118 Table 33, p.120-121, on by default), plus the nRF watchdog and the nPM1300 timer watchdog in power-cycle mode (PS p.112-113, firmware, not written). No copper change; TP1 has no ESD part. No reset on the wrist. Firmware should enter ship mode only for storage.

D4 (motor flyback) was reversed until 27 Dec (conducted VSYS to GND through Q1 whenever the motor ran): fixed, anode on MOTOR_N. Version A had the same error, fixed the same day.

## Power and charging on a 40 mAh cell
- **Charge current: the nPM1300 minimum is 32 mA = 0.8C (0.93C for 34.5 mAh).** Many small cells are rated 0.5C standard / 1C max: choose a cell that allows 1C. Termination 10 % = 3.2 mA. VTERM 4.20 V.
- NTC (R2) is on the board, not on the cell: it measures board temperature near the cell only. Keep the 0 / 45 C limits.
- Motor: ~60-75 mA is 1.5-1.9C peak. Firmware: PWM duty <= 50 %, buzz <= 0.5 s, not during LED bursts or flash erase.
- CVLED = 3 x 22 uF 0603 6.3 V. At 4.0 V bias assume ~8 uF each (~24 uF total, could be 15 uF; estimate, check the DC-bias curve of the bought part).
  Droop per pulse (2 greens x 100 mA x 3 us): 25 mV at 24 uF, 40 mV at 15 uF; budget 0.32 V. (Since 27 Dec the firmware uses 8 pulses, and a second burst 15.6 ms later when the signal is weak.) **Limit: <= 8 pulses per burst; float mode (20 us) <= 50 mA total.** The current firmware driver uses 16 pulses and a 32 us float pulse (ADPD_PULSES, ADPD_FLOAT_LED_WIDTH, sized for version A): change both for this board.

## Battery life (power_budget.py model, cell self-discharge scaled to the capacity)
Model assumes 90 % usable capacity, nRF52840 datasheet currents (nRF54L15 is expected to be lower; not re-derived), estimated optical coupling on dark skin. "x1.5 / x2 / x3" multiply the active currents for real firmware.

| 40 mAh | model | x1.5 | x2 | x3 |
|---|---|---|---|---|
| light (spot HR by day) | 30.7 d | 21.7 | 16.8 | 11.5 |
| typical (24 h HR, 45 min workout) | 13.8 d | 9.7 | 7.5 | 5.1 |
| heavy (2 h workout, live stream) | 9.0 d | 6.6 | 5.2 | 3.7 |

**Superseded, 27 Dec 2026: the table is too optimistic about the LEDs.** It takes the light from a datasheet curve; the firmware drives them about 2.4 times harder on dark skin (transfer ratio 30 nA/mA, a guess). `../power_budget.py`, last table, typical day:

| | model | x1.5 | x2 |
|---|---|---|---|
| 40 mAh | 9.7 d | 6.7 | 5.2 |
| 34.5 mAh | 8.4 d | 5.8 | 4.5 |
| 40 mAh, very weak signal (10 nA/mA), second burst on | 4.8 d | 3.2 | 2.5 |

Plan on **4-7 days typical**, 2-3 at worst. A second burst that is always on would cost about 40 %, so it switches on only below about 19 nA/mA.

## Cost change against version A (rough, nothing quoted)
- Module: ISP2454-LX about EUR 7-9 single (DigiKey EU listings, search snippet), similar to the Holyiot (Rs 870).
- Cheaper/dearer parts (WLCSP PMIC, 64 Mb flash, 40 mAh cell, smaller motor): not priced.
- PCB: 6-layer 0.8 mm with filled vias instead of 4-layer: guess +Rs 1,000-4,000 per 5 boards.
- Assembly: 0201s, three WLCSPs and an LGA module cannot be hand-soldered realistically; JLC must place nearly everything: guess +Rs 4,000-8,000 on a 5-board order (feeder fees, X-ray).
- **Overall guess: first build Rs 5,000-12,000 above version A's ~Rs 39,000 (that figure is for FIVE assembled bands, ../BOM_COST.md).** For two boards see ../../band-mech/AIR_SIZE_STUDY.md section 6: Rs 36,000-57,000, estimate. Get real quotes. Module and some ICs may not be in JLC's library.

## Firmware pin map (nRF54L15 in ISP2454; module pad in brackets). Version A pins unchanged.
| Signal | Pin |
|---|---|
| I2CA SCL / SDA | P1.11 (48) / P1.14 (45) |
| I2CB SCL / SDA (ADPD) | P1.12 (43) / P1.13 (41) |
| Flash SCK / MOSI / MISO / CS (plain SPI, no QSPI) | P2.01 (6) / P2.02 (46) / P2.04 (44) / P2.05 (42) |
| ADPD_INT / ADPD_GPIO1 | P1.04 (40) / P1.05 (38) |
| NPM_IRQ / TMP_ALERT | P0.04 (33) / P0.03 (34) |
| BMI_INT1 / BMI_INT2 | P1.07 (36) / P1.09 (39) |
| MOTOR_GATE / BOOST_EN | P1.06 (35) / P0.02 (32) |
| DBG_TX / DBG_RX | P0.00 (29) / P0.01 (27) |
| SWDIO / SWDCLK / nRESET | pads 28 / 30 / 13 |

No USB (nRF54L15 has none). Flash is W25Q64JW (8 MB, was 16 MB). ADPD GPIO2/3 are not connected. No 0R I2C links. No push button.
P1.x clock-capable pin choice is from Nordic DevZone and Zephyr examples, not re-checked in the product specification.

## Not verified
Insight SiP's own footprint file, RF/antenna performance in this case with a wrist and battery, ECG noise, optics/barrier, height stack in 3D, cell sourcing.

## Rebuild notes
The routed air.kicad_pcb is the master. gen/build_board.py regenerates the placement only (refuses to overwrite a routed board). Router and scripts: work/router, work/{manual,finish,silk,names}.py; final route file work/bak/air_final_v2.route.

## Check results (final air.kicad_pcb)
- ERC 0 errors / 0 warnings. KiCad DRC with refilled zones and schematic parity: **0 violations, 0 unconnected, 0 parity issues**.
- Pad-to-net against air.net: 291 pads, 0 missing, 0 mismatched (the 39 extra board nets are the no-connect pads).
- Antenna keep-out: no tracks or vias, zone fill stops at its edge (module's isolated mechanical pads only). All pads inside the outline; heights pass the shell/battery model (work/mcheck.py).
- 90 footprints, 6 layers, 217 vias 0.25/0.15, min track 0.09.
- Coupling (work/coup.py, 0.5 mm edge gap, outside the AFE fan-out): ECG/PD nets have 1.2 mm total beside a digital net on the same layer and 9.0 mm over one on an adjacent signal layer. No QSPI/flash crossing. Longest: ECG_VC2 3.6 mm adjacent (I2CA, debug UART, TMP_ALERT); ECG_IN5/6/8 about 1 mm over MOTOR_G2; PD3_A 1.3 mm over LED2B. ECG_E2 is 4 mm long. Crosstalk itself is not simulated or measured.
- Smallest same-layer gap ECG_IN5..IN8 to a digital track: 0.40-0.42 mm (IN6, IN8, IN7; IN5 0.85), slightly under the 0.5 mm aim.

## Fix round, 27 Dec 2026 (supersedes the counts above, the "No button" section and the 1 k in the RST wire)
- **Hardware LED cutoff:** Q2 (gate on VBUS, R20 100 k to GND) pulls the TPS61299 enable low while the charger is in. The MCU reaches it only through R19 10 k (net BOOST_EN_MCU, still P0.02; R8 100 k pull-down is on that side).
- **Dock reset:** wire pad TP9 (net RST_PAD, Ø1.3, beside the motor hole) -> R21 1 k -> Q3 gate (R22 100 k to GND), drain on SHPHLD; TVS5 on the pad. **The dock button now connects RST to +5 V, not GND.** > 10 s = power cycle. TP1 (SHPHLD) stays as a bare bench pad: do not wire it to a contact.
- Q2, Q3 = DMN62D1LFB-7B (Diodes DS40517 rev 3: VGS +-20 V, VGS(th) 0.6-1.0 V, 0.53 mm max high, pad layout p.5 identical to Q1's footprint). Not priced.
- Checks: ERC 0, DRC 0 / 0 unconnected / 0 parity, 308 pads match, heights and antenna keep-out clean, 98 footprints, 223 vias. ECG coupling unchanged (1.2 mm same layer, 9.0 mm adjacent). `work/clusters.py`: each net is one piece of copper. **Run it after every board change**: during this work the cutoff gate was unconnected while DRC reported 0 errors, because a net had been renamed.
- Scripts: work/airfix.py (placement), work/airroute.sh, work/finish.py, work/nothermal.py, work/names.py. Backup: work/bak/pre_fixround_2026-12-27/.

## Power chip's unused output pin, 27 Dec 2026 (night)
- SW2 (ball D7) of the nPM1300 was tied to GND. Nordic's reference circuits (PS v1.1 Fig. 56, 57) leave it open when BUCK2 is unused. It did nothing while BUCK2 stays off (VSET2 is grounded), but turning BUCK2 on in software would have shorted VSYS to GND. Now unconnected.
- Its ground hole moved to the neighbouring ball E7 (PVSS2), and two short tracks beside it (NPM_IRQ, VDD_1V8) were eased by up to 0.2 mm.
- ERC 0; DRC 0 violations, 0 unconnected, 0 parity issues; every net one cluster. Parts list and placement file unchanged. Backup: `band-hw/kicad-air/work/bak/pre_sw2_2026-12-27/`.

## Audit against the makers' datasheets, 27 Dec 2026 (night)
- ISP2454 (DS2454 R7 p.12-16): the drawing prints its dimensions, so all 62 pads were recomputed from the numbers: sizes equal, centres within 0.03 mm (`work/audit_isp.py`). All 48 pin names, every ground pad, the antenna link 20-22 and the antenna keep-out are right. The "scaled from the picture" caveat above no longer applies; Insight SiP's own footprint file has still not been compared.
- Pins and pads read again from the datasheets: nPM1300, ADPD4101, SFH7016, SFH2703, BMI270, TPS61299 pins, TMP117 pins, W25Q64JW, 19-237, DMN2300UFB4, DMN62D1LFB. Only SW2 was wrong.
- W25Q64JWUUIQ is not in the DTR datasheet's order table (that lists UUIM) but is sold in this package: https://www.lcsc.com/product-detail/C6604692.html
- Case fit unchanged (`band-mech/air/exports/clearance.txt`): it still depends on a 3.0 x 10 x 20 mm cell, and with every tolerance against it the skin side is 0.23 mm too tight. No battery is confirmed.

## ECG resistors and infrared LED pins, 2 Jan 2027
- R9, R11: 499 k -> 680 k, same 0201 pads (fault current 8.2 uA at 5.5 V, was 11.1).
- New R23 (127.95, 93.55, skin side) and R24 (126.35, 99.5, battery side), 680 k 0201: LED3A and LED4A to GND, so an unlit infrared LED cannot lift the ADPD4101 pin above 3.6 V. Same reasons as the standard board (its DESIGN.md, note at the top). About 11 uA from the battery while the boost is on.
- Only added copper: 14 short tracks, no via. No older part, pad, track or via moved. Parts 85 (39 battery side, 46 skin side).
- ERC 0; DRC 0 violations, 0 unconnected, 0 parity issues; every net one cluster; coupling unchanged (1.2 / 9.0 mm); case fit numbers unchanged.
- Scripts: `band-hw/work_audit/`. Backup: `band-hw/kicad-air/work/bak/pre_ecg_led_2027-01-02/`.
