# Board specification (standard band)

| Item | Value |
|---|---|
| Size | 30.8 x 22.0 mm, with a round 8.4 mm cut-out and two notched corners |
| Layers | 4 (order: F.Cu, In1.Cu = ground, In2.Cu, B.Cu) |
| **Thickness** | **0.8 mm** |
| Material | FR-4, standard Tg or better |
| Copper | 1 oz outside; inside weight as standard, please state it |
| Finish | ENIG |
| Smallest track | 0.095 mm (design rule 0.09 mm track and space) |
| Vias | 327 through vias, all 0.15 mm drill; pads 0.30 mm (318) and 0.25 mm (9) |
| **Via-in-pad** | **Yes, under the fine-pitch chips. Vias epoxy-filled and capped (plated over)** |
| Mask / print | green / white |
| Impedance control | none |
| Bare boards | 5 |
| Assembled boards | 2 |
| Assembly | both sides: 23 parts on top, 62 on the bottom, 85 in total |

## Parts that need care
- **U3** ADPD4101: WLCSP, 33 balls, 0.4 mm pitch, bottom side. X-ray, please.
- **U2** nPM1300 (QFN-32) and **U6** BMI270 (LGA-14): X-ray, please. U2's large pad needs a windowed paste opening.
- **U1** radio module: its antenna end **hangs 5.5 mm over the board edge** on purpose. Its pins 33 to 36 are unused and have **no pads on the board, on purpose** (vias come up there, under solder mask). No rail, tab or copper may sit under it. It is the heaviest part.
- **D1, D2, PD1 to PD4** are optical: no coating or wash residue on their faces.

## Not to be fitted
C15, R5, R6, R9, and everything named BT1, M1, E, J or TP (wire and contact pads).
