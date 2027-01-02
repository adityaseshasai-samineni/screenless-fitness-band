# Board specification (Air-size band)

For a factory quote. On hold: no battery has been found that fits this band.

| Item | Value |
|---|---|
| Size | 28.8 x 14.0 mm, rounded ends, with a round cut-out for the motor |
| Layers | 6 (order: F.Cu, In1.Cu = ground, In2.Cu, In3.Cu, In4.Cu, B.Cu) |
| **Thickness** | **0.8 mm** |
| Material | FR-4, standard Tg or better |
| Copper | 1 oz outside; inside weight as standard, please state it |
| Finish | ENIG |
| Smallest track and space | 0.09 mm |
| Vias | 223 through vias, all 0.15 mm drill with 0.25 mm pads |
| **Via-in-pad** | **Yes, under U1, U2 and U3. Vias epoxy-filled and capped (plated over)** |
| Impedance control | none |
| Assembly | both sides: 39 parts on top (battery side), 46 on the bottom (skin side), 85 in total |

Files: `air_gerber_jlc.zip` (board), `air_bom_jlc.csv` (parts), `air_cpl_jlc.csv` (positions, JLCPCB format), `air_pos_all.csv` (positions, plain), `air.step` (3D).

## Parts that need care
- **U3** ADPD4101 and **U2** nPM1300 are bare-chip (WLCSP) packages with balls you cannot see after soldering: X-ray, please.
- **U1** ISP2454 radio module: keep metal and copper away from its antenna end.
- **D1, D2, PD1 to PD4** are optical: no coating or wash residue on their faces.

## Not to be fitted
Everything named BT1, M1, E, J or TP (wire, contact and test pads).
