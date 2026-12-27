# CAD drawings and pictures

All of these come from the same design files the factory would use. They are computer models: no band has been built.

| What | Standard | Air |
|---|---|---|
| Finished pod | `standard-finished.png`, `standard-finished-skin-side.png` | `air-finished.png`, `air-finished-skin-side.png`, `air-side.png` |
| Every layer, named | `standard-exploded` (PNG, PDF) | `air-exploded` (PNG, PDF) |
| Charging contacts and spring pins | `standard-charging.png` | `air-charging.png` |
| Sizes, four views | `standard-case-sizes.png` | `air-case-sizes.png` |
| Metal parts | `standard-metal-parts.png`, 3D in `metal/` | flat outlines, `metal/air_plate_*.dxf` |
| Every board part, named | `standard-board-*-side.png`, PDF | `air-board-*-side.png`, PDF |
| Whole band in 3D | `standard-assembly.step`, `standard-dock-assembly.step` | `air-assembly.step` |

## What the pictures leave out
- Wires, solder, foam contacts, tape and glue (except the Air's slot epoxy and clear resin).
- The strap.
- Solder tabs on the Air's plates, and the Air dock's button and cable: not designed yet. The tip width of its spring pins is assumed.
- Colours are a suggestion. The parts are printed resin, so real ones will look rougher.

## Making them again
Python with build123d, numpy, matplotlib and pillow, plus g++. In this order:

```
python case/air/shell.py
python cad/standard.py && python cad/air.py && python cad/boards.py
python cad/web.py          # models for the web page
python cad/audit.py        # are all 83 parts there, in place, and do the charging pins meet the right pads?
python cad/render.py       # about 10 minutes; add --quick for a draft
python cad/web_images.py && python cad/make_it_real.py
```
