# Screenless fitness band

**[Take it apart in 3D](https://adityaseshasai-samineni.github.io/screenless-fitness-band/)** · **[Every component and file to make it](make_it_real.md)**

![The Air: a small graphite pod with four steel plates on top](cad/air-finished.png)

A personal, screenless, WHOOP-style wrist band: heart rate, ECG, skin temperature and motion, over Bluetooth to a phone. (The light sensor also has red and infrared LEDs, but the firmware does not calculate blood oxygen.) This repo holds the schematics, circuit boards, firmware, printable case and pictures.

Much of the firmware builds on **[loop0](https://github.com/Het-Bhavsar/loop0)** by Het Bhavsar: [thank you, and what came from where](#thank-you-loop0).

**Status (27 Dec 2026): design only.** Nothing has been ordered, built or tested. Both boards pass KiCad's electrical (ERC) and board (DRC) checks with 0 violations and 0 unconnected nets. That does not prove they work. On 27 Dec both boards' power chip had one unused pin (SW2) wrongly tied to ground; it is now open, as in Nordic's circuit. The Air's main chips were checked pad by pad and pin by pin against the makers' datasheets that day (`air/LAYOUT.md`).

| | [Standard](standard/) | [Air size](air/) |
|---|---|---|
| Body | 40 × 26 × 11.1 mm (47.2 long with strap lugs) | 34.8 × 16.5 × 8.3 mm |
| Board | 30.8 × 22 × 0.8 mm, 4 layers | 28.8 × 14 × 0.8 mm, 6 layers |
| Processor and Bluetooth | nRF52840 (Holyiot YJ-18039) | nRF54L15 (ISP2454) |
| Battery | 250 mAh (502030) | **none found that fits yet** |
| Battery life, estimated | 19–25 days | 4–7 days |
| Build order | **first** | later |

Both use an ADPD4101 light-sensor and ECG chip, 2× SFH7016 LEDs, 4× SFH2703 light sensors, BMI270 motion, TMP117 skin temperature and an nPM1300 charger.

## CAD drawings

| Standard | Air |
|---|---|
| [![Standard, every layer named](cad/standard-exploded.png)](cad/standard-exploded.png) | [![Air, every layer named](cad/air-exploded.png)](cad/air-exploded.png) |
| [Sizes](cad/standard-case-sizes.png) · [metal parts](cad/standard-metal-parts.png) · [PDF](cad/standard-case-and-assembly.pdf) | [Sizes and metal plates](cad/air-case-sizes.png) · [PDF](cad/air-case.pdf) |
| Every component named: [battery side](cad/standard-board-battery-side.png) · [skin side](cad/standard-board-skin-side.png) · [PDF](cad/standard-board-components.pdf) | Every component named: [battery side](cad/air-board-battery-side.png) · [skin side](cad/air-board-skin-side.png) · [PDF](cad/air-board-components.pdf) |
| [How it charges: contacts and spring pins](cad/standard-charging.png) | [How it charges: contacts and spring pins](cad/air-charging.png) |
| 3D: [whole band](cad/standard-assembly.step) · [dock](cad/standard-dock-assembly.step) | 3D: [whole band](cad/air-assembly.step) |

The pictures are computer renders: no band has been built. The scripts that draw them are in [cad/](cad/).

## Standard band

![Board, angled view](standard/images/board_angle.png)

| Battery side | Skin side |
|---|---|
| ![Battery side](standard/images/board_top.png) | ![Skin side](standard/images/board_bottom.png) |

Chips without a 3D model (radio module, light-sensor chip, charger and others) show as bare pads.

**Schematic:** [view it on the web page](https://adityaseshasai-samineni.github.io/screenless-fitness-band/#schematics) · [PDF, all pages](standard/schematic.pdf) · [overview](standard/images/schematic/1-overview.png) · [power](standard/images/schematic/2-power.png) · [processor](standard/images/schematic/3-mcu.png) · [optical and ECG](standard/images/schematic/4-optical.png) · [sensors](standard/images/schematic/5-sensors.png) · [memory](standard/images/schematic/6-memory.png) · [LED, motor, reset](standard/images/schematic/7-ui.png)

**Copper layers** (4, redrawn 27 Dec 2026; [on the web page](https://adityaseshasai-samineni.github.io/screenless-fitness-band/#copper))

![Copper layers of the Standard board](standard/images/copper_layers.png)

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

**Schematic:** [view it on the web page](https://adityaseshasai-samineni.github.io/screenless-fitness-band/#schematics) · [PDF, all pages](air/schematic.pdf) · [overview](air/images/schematic/1-overview.png) · [power](air/images/schematic/2-power.png) · [processor](air/images/schematic/3-mcu.png) · [optical and ECG](air/images/schematic/4-optical.png) · [sensors](air/images/schematic/5-sensors.png) · [memory](air/images/schematic/6-memory.png) · [LED, motor](air/images/schematic/7-ui.png)

**Copper layers** (6, redrawn 27 Dec 2026; [on the web page](https://adityaseshasai-samineni.github.io/screenless-fitness-band/#copper))

![Copper layers of the Air board](air/images/copper_layers.png)

![Wiring map](air/images/wiring_map.png)
![Case parts](air/case-images/views.png)
![Cuts through the case](air/case-images/sections.png)

## Printing the case and dock
Each part comes as STL (to print) and STEP (to edit).
- Standard case and dock: [case/print](case/print/)
- Air-size case and dock: [case/air/print](case/air/print/)

**Measure the dock's spring pins before printing it**: the sizes are at the top of [case/dock.py](case/dock.py). Print the dock in nylon, or PETG; brittle resin will snap. Nothing has been test-printed.

To change a part, edit the script and run it (Python with `build123d`, `numpy`, `matplotlib`, `numpy-stl`, `scipy`): `python pod.py`, `python dock.py`, or in `case/air` `python shell.py`. New files go to `exports/`. Notes: [standard](case/MECH.md), [Air](case/air/MECH.md).

**Parts to buy or have made:** [make_it_real.md](make_it_real.md) has everything in one list; [ORDER_LIST.md](ORDER_LIST.md) has stock and board makers. **Factory quote for the standard board:** [standard/quote](standard/quote/) (not sent, not an order).

**Putting it together:** [ASSEMBLY.md](ASSEMBLY.md), written for a first-timer.

## Firmware
See [firmware/](firmware/README.md). It builds for both bands but has never run on a real chip.

## Thank you, loop0

A big thank you to **[Het Bhavsar](https://github.com/Het-Bhavsar)**, who made **[loop0](https://github.com/Het-Bhavsar/loop0)**, an open, screenless band, and shared it with everyone. A large part of this firmware stands on that work. If you like this project, go and star loop0.

**What we took from loop0** (Apache-2.0, © 2026 Het Bhavsar)
- The driver for the light-sensor and ECG chip
- The minute log and the raw-signal log
- Step counting, ECG beat detection, heart-rate variability (HRV) and sleep
- The Bluetooth command protocol
- The Python SDK
- Parts of the main app, the Bluetooth code and the tests

**What we changed in it**
- Moved the driver from the ADPD4100 on SPI to the ADPD4101 on I2C, with our pins and LEDs
- Added a stronger low-light mode, meant for darker skin, and a colour mode
- Made the raw log work on our NOR flash instead of NAND
- Retuned the motion, step, HRV and ECG code for our sampling rates
- Extended the protocol to version 6 and updated the SDK to match

**What we added**
- Our own heart-rate algorithm, used in place of loop0's
- The standard Bluetooth heart-rate service, so ordinary phone apps can read the band
- Drivers for our charger, motion, temperature and motor parts, with fault handling
- Firmware support for our two boards (nRF52840 and nRF54L15)
- Both circuit boards, both cases, the charging docks and the assembly guide. No loop0 hardware or case files are used here.

File-by-file list: [firmware](firmware/app/lib/loop0/NOTICE.md) · [Python SDK](firmware/sdk/python/NOTICE.md). This is a separate project: loop0 and its author have not reviewed or endorsed it, and any mistakes here are ours.

## Licences
**Our own work is under the [MIT licence](LICENSE)**: circuit boards, cases, docks, documents, pictures and the heart-rate algorithm (`firmware/app/lib/hr`). You may use, change and sell it if you keep the licence notice.

These parts have their own licences, which still apply:
- **loop0's code, with our changes to it** (`firmware/app/lib/loop0`, `firmware/sdk`, and the files listed in its [notice](firmware/app/lib/loop0/NOTICE.md)): © 2026 Het Bhavsar, [Apache-2.0](firmware/app/lib/loop0/LICENSE)
- **Any other file marked `Apache-2.0` at the top**, which is most of the firmware: Apache-2.0
- **`firmware/app/lib/nsx-physiokit`**: Ambiq, [BSD-3-Clause](firmware/app/lib/nsx-physiokit/LICENSE)
- **Recorded test data** (`firmware/app/data` and `firmware/app/src/stream_data.c`): cut from PPG-DaLiA, CC BY 4.0 ([details](firmware/app/data/README.md))

## Opening the boards
Use KiCad 10: open `standard/band.kicad_pro` or `air/air.kicad_pro`.

**Design notes:** [electrical design](standard/DESIGN.md) (pins, supplies, values, risks) and the [battery-life calculator](standard/power_budget.py) (needs `numpy`); board notes for the [Standard](standard/LAYOUT.md) and the [Air](air/LAYOUT.md).

**Folder names in older notes and code comments.** The files were copied here from a working folder with other names: `band-hw/DESIGN.md` is `standard/DESIGN.md`, `band-hw/kicad` is `standard`, `band-hw/kicad-air` is `air`, `band-mech` is `case`, and `band-fw/app` is `firmware/app`. Anything under `work`, `bak` or `gen` is scratch work, a backup or a helper script and is not in this repo; nor are the size study and the makers' datasheets.

`fab/` in each folder has the Gerber zip, parts list, part positions and a 3D (STEP) board. **Before ordering**, read `LAYOUT.md` in that folder. Order 0.8 mm boards with filled and capped vias, and compare every chip's pin 1 with the factory's preview. The standard board's radio module pads were corrected on 27 Dec 2026 to the maker's printed numbers: lay a real module on the full-size [print sheet](standard/module-check/module_check_A4.pdf) before paying for boards. KiCad shows 4 expected warnings for that module's unused pins 33 to 36, which have no pads on purpose.

The notes mention scripts and notes that are not in this repo.
