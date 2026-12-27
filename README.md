# Screenless fitness band

A personal, screenless, WHOOP-style wrist band: heart rate, blood oxygen, ECG, skin temperature and motion, over Bluetooth to a phone. This repo holds the schematics, circuit boards, firmware, printable case and pictures.

**Status (27 Dec 2026): design only.** Nothing has been ordered, built or tested. Both boards pass KiCad's electrical (ERC) and board (DRC) checks with 0 violations and 0 unconnected nets. That does not prove they work. On 27 Dec both boards' power chip had one unused pin (SW2) wrongly tied to ground; it is now open, as in Nordic's circuit. The Air's main chips were checked pad by pad and pin by pin against the makers' datasheets that day (`air/LAYOUT.md`).

| | [Standard](standard/) | [Air size](air/) |
|---|---|---|
| Body | 40 × 26 × 11.1 mm (47.2 long with strap lugs) | 34.9 × 17 × 8.3 mm |
| Board | 30.8 × 22 × 0.8 mm, 4 layers | 28.8 × 14 × 0.8 mm, 6 layers |
| Processor and Bluetooth | nRF52840 (Holyiot YJ-18039) | nRF54L15 (ISP2454) |
| Battery | 250 mAh (502030) | **none found that fits yet** |
| Battery life, estimated | 19–25 days | 4–7 days |
| Build order | **first** | later |

Both use an ADPD4101 light-sensor and ECG chip, 2× SFH7016 LEDs, 4× SFH2703 light sensors, BMI270 motion, TMP117 skin temperature and an nPM1300 charger.

## Standard band

![Board, angled view](standard/images/board_angle.png)

| Battery side | Skin side |
|---|---|
| ![Battery side](standard/images/board_top.png) | ![Skin side](standard/images/board_bottom.png) |

Chips without a 3D model (radio module, light-sensor chip, charger and others) show as bare pads.

**Schematic:** [PDF, all pages](standard/schematic.pdf) · [overview](standard/images/schematic/1-overview.png) · [power](standard/images/schematic/2-power.png) · [processor](standard/images/schematic/3-mcu.png) · [optical and ECG](standard/images/schematic/4-optical.png) · [sensors](standard/images/schematic/5-sensors.png) · [memory](standard/images/schematic/6-memory.png) · [LED, motor, reset](standard/images/schematic/7-ui.png)

![Copper layers](standard/images/copper_layers.png)

**Where the wires go**

![Wiring map](standard/images/wiring_map.png)

**Case**

![Exploded view](standard/case-images/view_exploded.png)
![Cuts through the case](standard/case-images/view_section.png)

More: [board in the case](standard/case-images/view_board_plan.png) · [skin side](standard/case-images/view_cover_skin.png) · [cover inside](standard/case-images/view_cover_inside.png) · [shell outside](standard/case-images/view_shell_top.png) · [shell inside](standard/case-images/view_shell_inside.png)

**Charging dock**

![Dock](dock/view_dock.png)
![Dock wiring, seen from below](dock/dock_wiring.png)

## Air size

![Board, angled view](air/images/board_angle.png)

| Battery side | Skin side |
|---|---|
| ![Battery side](air/images/board_top.png) | ![Skin side](air/images/board_bottom.png) |

**Schematic:** [PDF, all pages](air/schematic.pdf) · [overview](air/images/schematic/1-overview.png) · [power](air/images/schematic/2-power.png) · [processor](air/images/schematic/3-mcu.png) · [optical and ECG](air/images/schematic/4-optical.png) · [sensors](air/images/schematic/5-sensors.png) · [memory](air/images/schematic/6-memory.png) · [LED, motor](air/images/schematic/7-ui.png)

![Copper layers](air/images/copper_layers.png)
![Wiring map](air/images/wiring_map.png)
![Case parts](air/case-images/views.png)
![Cuts through the case](air/case-images/sections.png)

## Printing the case and dock
Each part comes as STL (to print) and STEP (to edit).
- Standard case and dock: [case/print](case/print/)
- Air-size case and dock: [case/air/print](case/air/print/)

**Measure the dock's spring pins before printing it**: the sizes are at the top of [case/dock.py](case/dock.py). Print the dock in nylon, or PETG; brittle resin will snap. Nothing has been test-printed.

To change a part, edit the script and run it (Python with `build123d`, `numpy`, `matplotlib`, `numpy-stl`, `scipy`): `python pod.py`, `python dock.py`, or in `case/air` `python shell.py`. New files go to `exports/`. Notes: [standard](case/MECH.md), [Air](case/air/MECH.md).

**Parts to buy or have made:** [ORDER_LIST.md](ORDER_LIST.md). **Factory quote for the standard board:** [standard/quote](standard/quote/) (not sent, not an order).

**Putting it together:** [ASSEMBLY.md](ASSEMBLY.md), written for a first-timer.

## Firmware
See [firmware/](firmware/README.md). It builds for both bands but has never run on a real chip.

## Opening the boards
Use KiCad 10: open `standard/band.kicad_pro` or `air/air.kicad_pro`.

`fab/` in each folder has the Gerber zip, parts list, part positions and a 3D (STEP) board. **Before ordering**, read `LAYOUT.md` in that folder. Order 0.8 mm boards with filled and capped vias, and compare every chip's pin 1 with the factory's preview. The standard board's radio module pads were corrected on 27 Dec 2026 to the maker's printed numbers: lay a real module on the full-size [print sheet](standard/module-check/module_check_A4.pdf) before paying for boards. KiCad shows 4 expected warnings for that module's unused pins 33 to 36, which have no pads on purpose.

The notes mention scripts and notes that are not in this repo.
