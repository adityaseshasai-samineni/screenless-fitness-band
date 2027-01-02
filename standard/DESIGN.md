# DIY screenless fitness band — electrical design (pre-schematic) and power budget

**These are the working notes the Standard board was designed from.** They were written before the schematic, so parts of them are older than the board: the block marked "Changed 27 Dec 2026" overrides older lines, and [LAYOUT.md](LAYOUT.md) and the KiCad files are always right. Folder names in the notes are explained in the [main README](../README.md#opening-the-boards).

Status when written: pre-schematic. Nothing had been bought, simulated in SPICE, or laid out. All numbers are tagged
`[DS p.N]` (read in the datasheet PDF (not in this repo: the PDFs belong to the chip makers), **PDF page N**, not the printed page),
`[DS-fig]` (read off a graph by eye, ±10 %), or `[EST]` (my engineering estimate — verify on the bench).
Companion file: `power_budget.py` (numpy only; its full output is in §6).

**Changelog (rev 2)**
* **nRESET fixed.** P0.18 (module pin 21) is the nRF52840 nRESET pin and now stays `nRESET` (program `UICR.PSELRESET[0/1] = 18`; pulled up internally; routed to the TC2030 nRESET pad + a test pad). QSPI moved: only **CSN** changed, P0.18 → **P0.12** (module pin 17, edge castellation). SCK/IO0–IO3 unchanged (P0.19, P0.21, P0.23, P0.22, P1.00). See §2.1–2.2, §5. No other pin was touched; I2C/interrupt assignments unchanged.
* **Antenna clearance.** Mechanical layout reworked (see [MECH.md](../case/MECH.md)): module overhangs the PCB so the 5.5 mm antenna strip has no PCB/copper above or below, the battery stops 0.8 mm short of the strip (6.3 mm battery-free at the antenna end), and no screws/metal on the antenna side. PCB shrinks to ≈30.8 × 22 mm (was 34 × 22) — re-check routing area. Pogo pads moved to x = +9.5 mm (3.7 mm from the strip start).
* **Power budget (§6) is an upper bound on battery life**, not a prediction; see the note at the top of §6.


> **Changed 2 Jan 2027; this overrides older lines below.**
> - **ECG series resistors R14, R16: 499 kΩ → 680 kΩ.** With 5.5 V on a chip pin and the wearer earthed, 8.2 µA flows (was 11.1). Bandwidth 246 Hz (was 336), 98 Hz with 1 MΩ dry contacts (was 109).
> - **New R29, R30 = 680 kΩ from the two infrared LED cathodes (`LED3A`, `LED4A`) to GND.** An unlit cathode floats up towards `VLED`, and the boost passes VSYS through above about 4.1 V, so a full battery gives 4.24 V, not 4.0 V. With only 1 nA of leakage the IR pin could reach 3.7 V (typical LED) to 3.9 V (weakest LED, warm); the limit is 3.6 V. The resistors keep about 5 µA in the LED: 3.34 V typical, 3.59 V worst (model, not measured). A lower boost voltage would not help, because of the pass-through. Cost: about 11 µA from the battery while the boost is on.

> **Changed 27 Dec 2026 (fix round); this overrides older lines below.**
> - **LED cutoff in hardware.** Q2A (2N7002DW, gate on `VBUS`, 100 kΩ R26 to GND) pulls TPS61299 EN low whenever the charger is plugged in; the MCU drives EN only through R25 10 kΩ, so it cannot override it. EN sees about 1.6 V when on (threshold 0.84 V max) and about 0 V when cut (threshold 0.36 V min). The firmware rule stays as the first layer.
> - **Reset without a button.** SW1 is gone. Dock contact J4 (`RST_PAD`) → 1 kΩ → Q2B gate; Q2B pulls SHPHLD low. The dock button connects +5 V to J4: more than 10 s = full power cycle (nPM1300 PS p.118–121). SHPHLD itself is **not** on a contact: it has only a 50 kΩ pull-up, and sweat could pull it low. Off the dock no charging contact carries voltage. Leaving ship mode: put it on the dock. With the case open: short TP20 to GND.
> - U7 is the 0.8 mm W25Q128JWPIQ. USB, spare-GPIO and nPM1300-GPIO test pads are gone.

## 0. Decisions that deviate from, or sharpen, the brief

| # | Decision | Why |
|---|---|---|
| D1 | **Two I2C buses**: `I2C_A` always-on (nPM1300 0x6B, BMI270 0x68, TMP117 0x48), `I2C_B` on the gated rail (ADPD4101 0x24). 0 Ω footprints merge them. | A sensor whose supply is switched off clamps a shared bus through its ESD diodes. No address conflict exists either way. |
| D2 | nPM1300 **LOADSW1 → `VDD_OPT`** (ADPD4101 all four supplies + `I2C_B` pull-ups); **LOADSW2 → `VDD_FLASH`** (W25Q128JW). BMI270/TMP117 are *not* gated. | W25Q128JW standby is 10 µA typ [DS w25q128jw p.62] (1 µA in deep power-down), more than the BMI270 + TMP117 together. BMI270 must run for steps; TMP117 shutdown is only 0.15 µA [DS tmp117 p.6]. Gating the IMU/temp sensor buys nothing; gating flash and the AFE does. |
| D3 | **LED anode = 4.0 V** (TPS61299 VSEL = 22.6 kΩ), not 4.5 V. | ADPD LED pins are rated 3.6 V [DS adpd p.4 Table 3]; the pin of an *off* IR LED floats to ≈ VLED − 0.8 V. 4.0 V was meant to keep that ≤ 3.2 V (corrected 2 Jan 2027, note at the top: R29/R30 now do this) while the driver compliance (≈0.2–0.4 V at 100–200 mA, [DS-fig adpd p.13 Fig.6]) still fits a green LED at ≤100 mA (Vf ≈ 3.3 V [EST]). Raise to 4.3 V (18.2 kΩ) only if the bench shows green Vf + compliance > 3.9 V. |
| D4 | **TPS61299DRLR** (1.2 A limit, true shutdown, SOT-563 1.6×1.6 mm), not the WCSP. | Hand-solderable; the 50 mA/100 mA limit variants (TPS612993/4) exist only as 1.2×0.8 mm DSBGA [DS tps61299 p.41–44 orderable/package tables]. Use them if a reflow house assembles the board. |
| D5 | **RGB LED on nPM1300 LED0/1/2** (low-side 5 mA sinks, anode on VSYS), no nRF GPIOs. | [DS npm1300 p.81]. Consequence: on/off only, no PWM, 5 mA fixed per colour → use a dim LED or a shunt resistor across each colour. |
| D6 | **Button → nPM1300 SHPHLD only** (ship-mode wake, long-press reset, IRQ via nPM GPIO1). | SHPHLD is pulled to VBAT/VBUS (up to 5.5 V) by 50 kΩ [DS npm1300 p.118, p.120]; it cannot be wired to a 1.8 V nRF pin. Short press is read over TWI (SHPHLDSTATUS). |
| D7 | nPM1300 **QFN32** (5 GPIO) rather than WLCSP35 (4 GPIO). | Hand/hot-air assembly; QFN32 is the package in Table 35 [DS npm1300 p.151]. |
| D8 | "Fuel gauge" = **host-side** algorithm on nRF using nPM1300 VBAT/IBAT/NTC-temperature ADC; the nPM1300 has no coulomb-counter IC. | [DS npm1300 p.97–100 System Monitor]; no gauge block in the block diagram (p.11). |

## 1. Block diagram and power tree

```
                      ┌──────────── magnetic pogo (2 pins) ────────────┐
   dock 5 V ──►  VBUS_POGO ─[TVS]─[Schottky D_REV]─► VBUS ─┐          GND
                                                          │
 ┌─────────┐ NTC(10k,B3380)┌────────────────────────── nPM1300 (QFN32) ───────────────────────────────┐
 │ LiPo    │◄────────────►│ NTC   VBUS─SYSREG(500 mA)─► VSYS ──────┬──► TPS61299 ► VLED 4.0 V ► 2×SFH7016 anodes
 │ 250 mAh │  VBAT ◄─────►│ VBAT ◄─ CHARGER 124 mA ─►(power path)  ├──► motor FET (ERM) , RGB anode
 │ +PCM    │              │                          PVDD ► BUCK1 ─► VOUT1 1.8 V ──┬─► VDD_1V8 (always on)
 └─────────┘              │ SHPHLD ◄─ button                                      │    nRF module, BMI270, TMP117,
                          │ LED0/1/2 ─► RGB cathodes   LSIN1/2 ◄──────────────────┤    nPM VDDIO, I2C_A pull-ups
                          │ GPIO1 ─► IRQ → nRF        LOADSW1 ─► VDD_OPT ──────── ADPD4101 (AVDD/DVDD1/2/IOVDD), I2C_B pull-ups
                          │ SCL/SDA ◄─ I2C_A          LOADSW2 ─► VDD_FLASH ────── W25Q128JW
                          │ VBUSOUT ─► nRF VBUS pin    BUCK2 disabled (VSET2→GND)  │
                          └────────────────────────────────────────────────────────┘
 
              I2C_A (TWIM0) ─┬─ nPM1300 0x6B ─ BMI270 0x68 ─ TMP117 0x48
 nRF52840 ──  I2C_B (TWIM1) ──── ADPD4101 0x24 ──► LED1A/1B/2A/2B/3A/4A ─► 6 LED cathodes ;  IN1-4 ◄ 4×SFH2703 ;
 (Holyiot      QSPI ───────────── W25Q128JW                                IN5/6 ◄ ECG E1/E2 (680k + 470p) ; IN7/8 ◄ lead-off ; VC2 ► E3
  YJ-18039)    GPIO ─ BOOST_EN, MOTOR, IRQs, UART-dbg ;  SWD pads ; USB D+/D− pads (optional)
```

Power rails (battery 3.0–4.2 V, PCM cut-off 3.0 ±0.1 V, release 3.5 V [DS battery p.7]):

| Rail | Source | Loads | Notes |
|---|---|---|---|
| `VBUS` | pogo → TVS → Schottky | nPM1300 VBUS (abs max 22 V [DS npm1300 p.17], OVP 5.5 V p.22) | default input limit 100 mA until FW writes VBUSINILIM0 (500 mA) [DS p.20] |
| `VSYS` | nPM1300 (VBUS passthrough or battery FET) | BUCK1 (PVDD), TPS61299 VIN, motor, RGB anodes, LOADSW (inputs may not exceed VSYS) | do **not** feed loads from VBAT directly [DS p.148] |
| `VDD_1V8` | BUCK1, VSET1 = 47 kΩ [DS p.47 Table 18], ±5 % [DS p.49] | nRF, BMI270, TMP117, nPM VDDIO, I2C_A pull-ups, LSIN1/LSIN2 | 1.71–1.89 V worst case; ADPD max is 1.9 V, TMP117/nRF min 1.7 V — see risk R5 |
| `VDD_OPT` | LOADSW1 (R_on 0.2 Ω, 100 mA [DS p.72]) | ADPD4101, I2C_B pull-ups | off when no PPG/ECG; active pull-down 2 kΩ discharges it |
| `VDD_FLASH` | LOADSW2 | W25Q128JW (Vcc 1.7–1.95 V [DS w25q p.4]) | off except during log writes/reads |
| `VLED` | TPS61299 from VSYS | SFH7016 anodes (both LEDs, all colours) | EN from nRF `BOOST_EN`; FW rule: EN high only while ADPD powered and VBUS absent |
| `VBUSOUT` | nPM1300 (7.5 Ω) | nRF `VBUS` pin 22 only (sense / optional USB) | "only for host sensing, not a source" [DS p.149] |

## 2. Pin map

### 2.1 Module facts (Holyiot YJ-18039, [DS holyiot p.6–8])
* 22.3 × 15.5 × 1.6 mm. **Castellated edge pins 1–37** + **18 inner LGA pads 38–55** (P1.14, P1.12, P0.25, P0.11, P1.08, P0.27, P0.08, P0.06, P0.26, P1.07, P1.05, P0.24, P0.20, P0.17, P0.15, P0.14, P0.13, P0.16). I use **edge pins only** so the module can be hand-soldered and inspected; 28 edge GPIOs are enough.
* Antenna = the 5.5 mm strip at the top of the drawing (above pins 1/37), PCB antenna or IPX. Host-board rule: no copper (any layer), no battery, no steel within that strip; let it overhang the PCB edge by several mm ("extend several mm without ground under the antenna at the edge of the host PCB", or place the module at the host-PCB corner so the antenna sticks out beyond the ground plane) [DS holyiot p.9 §4]. The datasheet gives no exact keep-out number; I use the full 5.5 mm strip + ≥1 mm lateral margin with no metal at any height, and the whole strip overhanging the PCB edge. The mechanical model uses the real 22.3 × 15.5 mm module.
* `VDD-nRF` (pin 14) 3.9 V max; `VBUS` (22) 5.8 V max; no VDDH, no DEC/DCC pin, no P0.00/P0.01 (so the 32.768 kHz crystal is presumably on the module — **unconfirmed**, R6). Only three GND castellations (1, 25, 37).
* NFC pins P0.09/P0.10 default to NFC; left unconnected (if used as GPIO set `UICR.NFCPINS` [DS nrf OPS p.45]). P0.18 (pin 21) is the nRF52840 **nRESET** pin once `UICR.PSELRESET[0]=[1]=18` is programmed (it is a plain GPIO until then); it is **reserved for nRESET** and no longer used for QSPI. Wire it to the TC2030 nRESET pad and a test pad (reset = short to GND); no external pull-up needed (internal ≈13 kΩ), add 100 nF only if bench noise resets the chip. Recovery path is also SWD `ERASEALL`.
* The 2017 nRF52840 OPS is preliminary; its pin table lists the "recommended" QSPI pins as P0.18 (CSN), P0.19 (SCK), P0.21/P0.22/P0.23/P1.00 (IO) [DS nrf OPS p.15]. That CSN pin is nRESET on final silicon, so it is **not** used. Final-silicon DK uses P0.17 (CSN) / P0.20 (IO0), but both are inner LGA pads on this module (unusable by hand). QSPI pins are freely mappable, so I keep SCK/IO0–3 on the recommended edge pins (P0.19, P0.21, P0.23, P0.22, P1.00) and move only CSN to edge pin P0.12 (pin 17), adjacent to the other QSPI pins (17–21, 26–27 region).

### 2.2 nRF52840 allocation

| Module pin | nRF GPIO | Net | Dir | Notes |
|---|---|---|---|---|
| 14 | VDD | `VDD_1V8` | in | 1.8 V supply |
| 1, 25, 37 | GND | GND | | |
| 12 | P0.04 | `I2CA_SCL` | OD | TWIM0 (any pin OK); 2.2 kΩ pull-up to VDD_1V8 |
| 13 | P0.05 | `I2CA_SDA` | OD | idem |
| 10 | P0.30 | `I2CB_SCL` | OD | TWIM1, pull-up to **VDD_OPT** |
| 11 | P0.31 | `I2CB_SDA` | OD | idem |
| 9 | P0.29 | `ADPD_INT` | in | ADPD GPIO0 (FIFO-threshold interrupt "Interrupt X") [DS adpd p.25] |
| 8 | P0.28 | `BMI_INT1` | in | step-counter / watermark |
| 7 | P0.02 | `NPM_IRQ` | in | nPM1300 GPIO1 (button, charger, VBUS, ADC events) [DS npm1300 p.85] |
| 6 | P0.03 | `TMP_ALERT` | in | optional (10 kΩ pull-up DNP) |
| 4 | P1.13 | `BMI_INT2` | in | optional |
| 5 | P1.15 | `ADPD_GPIO1` | in | optional (slot/timestamp sync) |
| 2 | P1.11 | `BOOST_EN_MCU` | out | through R25 10 kΩ to TPS61299 EN (`BOOST_EN`); 100 kΩ pull-down and Q2A at EN |
| 3 | P1.10 | `MOTOR_GATE` | out | GPIO or PWM into motor FET gate |
| 17 | P0.12 | `QSPI_CSN` | out | 10 kΩ pull-up to **VDD_FLASH** (/CS must track Vcc [DS w25q p.10]) |
| 21 | P0.18 | `nRESET` | in | hardware reset: TC2030 nRESET pad + test pad; `UICR.PSELRESET` = 18; **not a GPIO** |
| 20 | P0.19 | `QSPI_SCK` | out | |
| 19 | P0.21 | `QSPI_IO0` (DI) | io | |
| 18 | P0.23 | `QSPI_IO1` (DO) | io | |
| 26 | P0.22 | `QSPI_IO2` (/WP) | io | 10 kΩ pull-up to VDD_FLASH |
| 27 | P1.00 | `QSPI_IO3` (/HOLD) | io | 10 kΩ pull-up to VDD_FLASH |
| 15 | P0.07 | `DBG_TX` | out | UART log pad (optional) |
| 16 | P1.09 | `DBG_RX` | in | UART pad |
| 31 / 32 | SWDCLK / SWDIO | `SWCLK` / `SWDIO` | | 6-pad Tag-Connect TC2030 footprint (VDD, SWDIO, SWDCLK, GND, **nRESET = P0.18**; SWO NC) |
| 22 | VBUS | `NPM_VBUSOUT` | in | 1 µF at nPM VBUSOUT; 5.8 V max |
| 23 / 24 | D− / D+ | – | | not connected (test pads removed 27 Dec) |
| 28, 29, 30, 33, 34 | P1.03, P1.01, P1.02, P1.04, P1.06 | spare | | not connected (test pads removed 27 Dec) |
| 35, 36 | P0.09, P0.10 | NC | | NFC pads |

Free analog-capable pins kept for later (P0.02/03 used only for IRQ): none needed — battery, NTC and VBUS are measured by the nPM1300 ADC.
When `VDD_FLASH` is off, FW must drive QSPI_CSN/SCK/IO low (or disconnect) before cutting power, otherwise the flash is back-fed through its I/O diodes.
When `VDD_OPT` is off, FW must set I2CB_SCL/SDA low/disconnected for the same reason.

### 2.3 Buses and addresses

| Bus | Device | 7-bit addr | Source | Speed |
|---|---|---|---|---|
| I2C_A | nPM1300 | **0x6B** (110 1011) | [DS npm1300 p.121] | ≤1 MHz |
| I2C_A | BMI270 | **0x68** (SDO→GND; 0x69 if SDO→VDDIO) | [DS bmi270 p.128] | |
| I2C_A | TMP117 | **0x48** (ADD0→GND; 0x49/0x4A/0x4B alt.) | [DS tmp117 p.4] | |
| I2C_B | ADPD4101 | **0x24** default (re-programmable, keyed write 0x4AD to reg 0x00B6/0x00B7) | [DS adpd p.85] | FM+ supported [p.26] but nRF52840 TWIM tops out at 400 kHz → use 400 kHz |
| QSPI | W25Q128JW | — | [DS w25q p.5] | 16–32 MHz; set QE=1 for quad |

**No address conflict** (0x24, 0x48, 0x68, 0x6B all distinct; they remain distinct if the 0 Ω links merge the buses).
Pull-ups: 2.2 kΩ on each bus (VDD 1.8 V, ≤ 100 pF → rise ≈ 0.85·R·C = 160 ns ≪ 300 ns; sink current 0.8 mA ≪ the 3 mA minimum I_OL of every device; min R = (1.8−0.4)/3 mA = 470 Ω).

### 2.4 nPM1300 pins

| nPM1300 pin | Net | Note |
|---|---|---|
| 13 SDA / 14 SCL | `I2CA_SDA/SCL` | |
| 12 VDDIO | `VDD_1V8` | 100 nF; must be present in all modes except ship/hibernate [DS p.121] |
| 7 GPIO0 | – | not connected |
| 8 GPIO1 | `NPM_IRQ` | push-pull to nRF; configure as interrupt |
| 9–11 GPIO2–4 | – | not connected |
| 15 SHPHLD | `BTN_N` | Q2B drain (dock reset), TP20 |
| 17 VSET1 | 47 kΩ 1 % to GND | 1.8 V |
| 16 VSET2 | GND (<100 Ω) | BUCK2 off; "do not leave VSET floating" [DS p.48] |
| 5 SW2 | open | as in reference Fig.56 [DS p.158]; it was wrongly tied to GND until 27 Dec 2026 |
| 6 PVSS2 | GND | same figure; 32 VOUT2 → VSYS |
| 18 NTC | `NTC` | 10 kΩ (B25/50 3380 K, 1 %) to AVSS, thermally glued to the cell; ≤100 pF in parallel [DS p.29] |
| 19 VBAT | `VBAT` | 2.2 µF |
| 20 VSYS, 4 PVDD | `VSYS` | 2×10 µF |
| 21 VBUS / 22 VBUSOUT | `VBUS` / `NPM_VBUSOUT` | 1 µF each |
| 23 CC1, 24 CC2 | GND | allowed when no Type-C [DS p.21] |
| 25/26/27 LED0/1/2 | RGB cathodes (R,G,B) | anode → VSYS |
| 28 LSIN1, 30 LSIN2 | `VDD_1V8` | |
| 29 LSOUT1 / 31 LSOUT2 | `VDD_OPT` / `VDD_FLASH` | 1 µF each |
| 1 VOUT1, 3 SW1, 2 PVSS1 | 1.8 V, 2.2 µH, GND | |
| 33 AVSS (exposed pad) | GND | |

Configuration the firmware must write at boot (no register map copied; values from the datasheet text):
charge current **124 mA** (BCHGISETMSB = 31, LSB = 0; steps are 2 mA so 125 mA is not representable; check formula on p.28–29), VTERM **4.20 V** (cell is 4.200 ± 0.020 V [DS battery p.3]; PCM trips at 4.28 ± 0.05 V p.7), VTERMR (warm) ≈ 4.10 V, NTC thresholds TCOLD 0 °C / TCOOL 10 °C / TWARM = THOT = **45 °C** (cell charges only 0–45 °C, discharges −20…60 °C [DS battery p.3]; register values from Table 13 p.30), ITERM 10 % (12 mA; cell end-current is 5 mA), VBUS limit 500 mA, NTC type = 10 kΩ (`ADCNTCRSEL`), LOADSW1/2 as switches (not LDO), SHPHLD press time.

## 3. Component values

Capacitors X5R/X7R unless C0G noted; derate X5R ≥ 50 % at DC bias.

| Block | Ref | Value | Source |
|---|---|---|---|
| nPM1300 | C_VBUS 1 µF 10 V; C_VBUSOUT 1 µF; C_VSYS 2×10 µF 25 V; C_VBAT 2.2 µF 16 V; C_VOUT1 10 µF; C_VDDIO 100 nF; C_LSOUT1/2 1 µF each; L1 2.2 µH (DCR ≤ 400 mΩ, Isat > 350 mA, Imax > 200 mA); R_VSET1 47 kΩ 1 % | [DS npm1300 p.48 Tables 20/21, p.158 Fig.56 + Table 40] |
| nPM1300 TWI | R pull-ups 2.2 kΩ | §2.3 |
| Battery | R_NTC 10 kΩ 1 % B3380; 2-pin connector or wire pads (AWG28 wires, 20 ± 2 mm [DS battery p.8]) | [DS npm1300 p.29] |
| TPS61299DRLR | C_IN 10 µF 10 V (≥2.2 µF effective required); L 1 µH, Isat ≥ 2.3 A (Cyntec HTTH16080H-1R0MSR-99, 1.6×0.8×0.8 mm, or INPAQ WIP252010P-1R0ML); C_OUT ≥ 5×0.8 µF effective min, 10 µF typ; R_VSEL 22.6 kΩ 1 % (<10 pF parasitic) → **4.0 V normal mode** (12.1 kΩ = 4.5 V, 14.7 kΩ = 4.5 V fast, 18.2 kΩ = 4.3 V) ; EN has 800 kΩ internal pull-down | [DS tps61299 p.5, 14, 20] |
| **CVLED** | **2 × 22 µF 0805 X5R 10 V (≈ 2 × 11 µF effective at 4 V)** at the boost output + a footprint for a 3rd; **1 µF 0402 at each SFH7016 anode pair** | ADPD Eq.(1): `C = t_pw·I_max / (VLED_min − (VFB_max + Vcomp))` [DS adpd p.17]. VLED_min = 4.0 × 0.98 = 3.92 V (TPS ±2 % [DS tps61299 p.6]); VFB_max (green @100 mA) ≈ 3.3 V [EST], Vcomp ≈ 0.3 V [DS-fig adpd p.13 Fig.6]. Two greens × 100 mA × 3 µs → **1.9 µF per pulse**; the datasheet warns to add margin for multiple pulses and derating, so ×8 pulses ≈ 15 µF effective, ≈ 30 µF nominal X5R. A 20 µs float-mode pulse at 2×50 mA needs ≈ 4 µF/pulse — keep float-mode LED current ≤ 50 mA total or add the 3rd 22 µF. |
| ADPD4101 | AVDD 1 µF + 0.1 µF; DVDD1, DVDD2 0.1 µF each; IOVDD 0.1 µF; **VREF 1 µF to AGND**; **VC1 1 µF**; optional series 0 Ω/ferrite from `VDD_OPT` into the ADPD island | [DS adpd p.11 pin table; UG-1795 p.8 schematic C4–C8: 1 µF, 0.1 µF ×2, 1 µF VC1, 0.1 µF IOVDD] |
| ADPD ECG | **2 × 680 kΩ** series (E1→IN5, E2→IN6; the datasheet shows 500 kΩ), **470 pF C0G** IN5–IN6 | [DS adpd p.44 Fig.52], raised 2 Jan 2027 for fault current |
| ADPD lead-off (3-electrode) | E1 → 25 kΩ + (100 pF + 100 pF in series ≈ 50 pF) → IN7; E2 → same → IN8; E3 → (100 pF series pair) + 25 kΩ → VC2 | [DS adpd p.47 Fig.54] |
| TMP117 | C 100 nF; ADD0 → GND; pull-ups shared | [DS tmp117 p.33 §power-supply] |
| BMI270 | VDD 100 nF, VDDIO 100 nF; SDO → GND, CSB → VDDIO, ASDx/ASCx/OCSB/OSDO DNC | [DS bmi270 p.135 Table 22] |
| W25Q128JW (WSON-8 6×5, code P) | 100 nF at Vcc; 10 kΩ pull-ups on /CS, /WP, /HOLD to VDD_FLASH | [DS w25q p.5, p.10] |
| Motor | N-MOSFET with R_DS(on) specified at V_GS = 1.8 V (e.g. SOT-23/SC-70 20 V part; **verify in its datasheet**), 100 kΩ gate pull-down, 100 Ω gate series, Schottky flyback across the ERM, 10 µF at motor supply, FW limits duty when VSYS > 3.6 V (USB) | [EST] |
| RGB | common-anode LED on VSYS, cathodes to LED0/1/2 | [DS npm1300 p.81] |
| Pogo | TVS: standoff ≥ 5.5 V, clamp < 22 V, ≥ 1 A surge; reverse Schottky ≥ 1 A (≈0.3 V drop; VBUS_min operating 4.0 V [DS npm1300 p.18]) | [EST] |
| ECG ESD | 3 × bidirectional TVS ≤ 0.5 pF, leakage ≤ 10 nA, ≥ ±8 kV contact, placed at the contact *before* the 680 kΩ/25 kΩ | [EST] — leakage forms an error current into a 1 MΩ source |
| Button ESD | 1 × TVS 0402, ≥ 8 kV | [EST] |

## 4. Optical / mechanical layout guidance (dark skin)

What the datasheets actually say, then my additions:

* **Light barrier**: UG-1795 fits a metal baffle between LEDs and the photodiode to block optical crosstalk [DS ug-1795 p.1 features, p.14 baffle points]. The eval board uses 3 green + 1 red + 1 IR LED and a *single 7 mm² PD* — and states float mode for very low CTR [DS ug-1795 p.7; adpd p.32]. Use an opaque (black) wall that reaches the window glass/plastic; no light path inside the window material between LED and PD (use a window with separate LED/PD apertures or an opaque barrier fully through the window).
* ADPD datasheet: **float mode is the tool for CTR < 5 nA/mA** and permits limiting green LED current to ≈10 mA so that the LED can run without a boost [DS adpd p.32]. Dark skin sits near that regime for green → plan to use float mode with 4-pulse (dark/lit/lit/dark) groups for ambient rejection.
* SFH7016 [DS sfh7016 p.2–5, 13]: 1.85 × 1.65 × 0.6 mm, 6 pads; green 530 nm (die 0.5×0.5 mm, 4 mW/sr @ 20 mA), red 655 nm, IR 940 nm; **common anode** (pads 2 and 5), cathodes: pin 1 = IR, 3 = green, 4 = red, 6 = NC; I_F pulsed max 0.75 A green (≤50 µs, D ≤ 0.005), 0.3 A red, 1 A IR; DC max 30/40/60 mA; half-angle 60°.
* SFH2703 [DS sfh2703 p.5, 8]: 3.2 × 2.0 × 0.6 mm, **3.27 mm² each** (4 PDs = 13.1 mm², 1.9× the eval-board PD), 400–1100 nm, 9 pF @ 5 V (expect 3–10× more at the ADPD's ~0 V bias → ~35–100 pF for four in parallel, comparable to the 70 pF used in the ADPD noise plots p.13), cathode left / anode right.

My recommendations (spacings are engineering judgement, not datasheet values — tune on a bench with real skin):

```
        back view (skin side), ≈ 22 mm Ø optical island, window recessed ≤ 0.3 mm proud of the case
        ┌────────────────────────────────────────────────┐
        │   [PD1]            ┌──────┐            [PD3]    │   PD = SFH2703 (3.2×2.0), long axis tangential
        │                    │ LED1 │ SFH7016 #1           │   LED1/LED2 centres 5 mm apart
        │      ▓▓▓ opaque ring wall around each LED ▓▓▓   │   LED centre → PD nearest edge ≈ 3.5–4.5 mm
        │                    │ LED2 │ SFH7016 #2           │   (≈ 5.5–6.5 mm centre-to-centre)
        │   [PD2]            └──────┘            [PD4]    │   TMP117 pad + 2 steel ECG contacts outside the
        └────────────────────────────────────────────────┘   optical island, E1/E3 on the back, E2 on top face
```
* Both LEDs inside the PD ring so the two greens can be fired together (drivers 1A + 2A) — that doubles light for the same pulse width; red 1B + 2B; IR 3A + 4A. **Driver map** (one side per driver per slot, max 200 mA per driver, 400 mA total [DS adpd p.17]): LED1A = LED#1 green, LED1B = LED#1 red, LED2A = LED#2 green, LED2B = LED#2 red, LED3A = LED#1 IR, LED4A = LED#2 IR, LED3B/LED4B NC (leave floating [DS adpd p.11]).
* All four PDs: anodes on IN1–IN4 (IN1 = PD1, IN2 = PD2, IN3 = PD3, IN4 = PD4); cathodes tied to `VC1`. The firmware uses `INP12 = 0101`, `INP34 = 0101`: **IN1 + IN3 go to channel 1, IN2 + IN4 to channel 2** [DS adpd p.90–91], i.e. channel 1 = PD1 + PD3, channel 2 = PD2 + PD4. Positions (pod mm, LED packages centred on the origin):
  * Version A: channel 1 = PD1 (+4.8, +1.9) and PD3 (−1.7, −4.0), one on each side of the LEDs; channel 2 = PD2 (+4.8, −1.9) and PD4 (+1.7, −4.0), **both on the +x / −y side**, so channel 2 does not see both sides.
  * Version B (LEDs at x = −1.6): channel 1 = PD1 (−6.5, +1.8) and PD3 (+2.4, +1.8); channel 2 = PD2 (−6.5, −1.8) and PD4 (+2.4, −1.8). Both channels have a photodiode on each side.
  This gives ≈ 2× the eval-board PD area; melanin absorbs green ≈ 4–5× more than on light skin [EST] → I assume ≈ 30 nA/mA effective CTR for green (reference points in the datasheet are 100 and 150 nA/mA) and **budget 5× the datasheet LED power**.
* Wavelength diversity: green alone is the weakest on dark skin; keep red and IR slots available for HR fall-back during sleep/low perfusion (SpO₂ needs red + IR anyway). Use IR for motion/contact detection (proximity) to gate the green slots.
* Keep PD traces short and guarded (≤ 10 mm, ground pour *on the next layer*, no switching nets under them); place the TPS61299, its inductor and the motor driver ≥ 15 mm from the PD island and on the opposite board side; keep the ADPD within ~8 mm of the PDs. LED return currents (up to 400 mA pulses) go to `LGND` pin B5 with a short wide path — the ADPD datasheet separates LGND/AGND/DGND/IOGND pins [DS adpd p.11–12]; tie them at one point at the package.
* Skin contact pressure: window slightly proud and the band tight enough for steady contact; a gap lets ambient light in and raises DC; use black gasket round the window.
* **TMP117 (WSON-6 2×2 mm)** [DS snia021 p.5]: on the skin side of the board, exposed pad soldered to the land with ≥ 2 vias to a large bare-copper island on the skin face; minimise FR-4 thickness under it (0.8 mm or thinner board); isolate the island with slots/cut-outs from the warm boost/LED region; couple to skin through a thin thermally conductive pad or epoxy and, if wanted, a steel disc (steel k ≈ 16–24 W/mK vs FR-4 0.4 [DS snia021 p.4 Table 1]) — **not** the ECG contacts (they are electrically live).
* **ECG contacts**: two on the back, one on top (finger). E1 = left-wrist back contact → 680 kΩ → IN5; E2 = top contact → 680 kΩ → IN6; E3 = second back contact → 25 kΩ/≈50 pF (2×100 pF series) → VC2 (body drive, lead-off). Steel contacts through the case: seal with gasket/epoxy; keep wire runs short (<15 mm) and away from the boost inductor; place TVS at the contact.
* Antenna side faces away from skin and the cell (§2.1). Put the cell flat above the PCB on the top side; NTC taped to its face.

## 5. Draft netlist (KiCad entry table)

`U1` Holyiot YJ-18039 (module pin no.), `U2` nPM1300 QFN32, `U3` ADPD4101 WLCSP33, `U4` TPS61299DRLR (1 VIN, 2 SW, 3 EN, 4 VSEL, 5 VOUT, 6 GND [DS tps61299 p.4]), `U5` TMP117 WSON-6 (1 SCL, 2 GND, 3 ALERT, 4 ADD0, 5 V+, 6 SDA [DS tmp117 p.4]), `U6` BMI270 LGA-14 (1 SDO, 2 ASDx, 3 ASCx, 4 INT1, 5 VDDIO, 6 GNDIO, 7 GND, 8 VDD, 9 INT2, 10 OCSB, 11 OSDO, 12 CSB, 13 SCx, 14 SDx), `U7` W25Q128JWPIQ WSON-8 (1 /CS, 2 DO/IO1, 3 /WP/IO2, 4 GND, 5 DI/IO0, 6 CLK, 7 /HOLD/IO3, 8 VCC), `D1/D2` SFH7016 (1 IR-K, 2 A, 3 G-K, 4 R-K, 5 A, 6 NC), `PD1–PD4` SFH2703 (A/K), `BT1` cell, `SW1` button, `LED1` RGB, `M1` ERM, `Q1` motor FET, `L1` 2.2 µH (BUCK1), `L2` 1 µH (boost), `RT1` NTC.
ADPD4101 ball names: LED1A A5, LED2A A4, LED3A A3, LED4A A2, LED4B A1, LGND B5, LED1B B4, LED2B B3, LED3B B2, GPIO2 B1, GPIO0 C5, GPIO1 C4, GPIO3 C3, SDA C2, SCL C1, AVDD D5, DVDD2 D4, IOVDD D3, VREF E5, AGND E4, IOGND E3, DGND E2, DVDD1 E1, VC1 F5, IN1 F4, IN3 F3, IN5 F2, IN7 F1, VC2 G5, IN2 G4, IN4 G3, IN6 G2, IN8 G1 [DS adpd p.11–12].

| Net | Pins |
|---|---|
| `GND` | U1.1, U1.25, U1.37; U2.33(AVSS), U2.2, U2.6, U2.16(VSET2), U2.23, U2.24; U3.E4, E3, E2, B5 (via single-point tie); U4.6; U5.2; U6.6, U6.7, U6.1(SDO); U7.4; all cap grounds; TVS grounds |
| `VBUS_POGO` | pogo pad 1 → TVS → D_REV anode |
| `VBUS` | D_REV cathode, U2.21, C_VBUS |
| `NPM_VBUSOUT` | U2.22, C_VBUSOUT, U1.22 |
| `VBAT` | BT1+, U2.19, C_VBAT |
| `VSYS` | U2.20, U2.4(PVDD), U2.32(VOUT2), C_VSYS×2, U4.1, C_IN(U4), M1 supply (+), RGB `LED1` common anode |
| `SW1` | U2.3, L1.1 |
| `VDD_1V8` | L1.2, U2.1(VOUT1), C_VOUT1, U2.12(VDDIO), U2.28(LSIN1), U2.30(LSIN2), U1.14, U5.5, U6.5, U6.8, U6.12, I2CA pull-ups, C_decoupling each |
| `VDD_OPT` | U2.29(LSOUT1), C_LSOUT1, U3.D5(AVDD), U3.D4(DVDD2), U3.E1(DVDD1), U3.D3(IOVDD), I2CB pull-ups |
| `VDD_FLASH` | U2.31(LSOUT2), C_LSOUT2, U7.8, 100 nF, pull-ups of /CS /WP /HOLD |
| `I2CA_SCL` | U1.12 (P0.04), U2.14, U5.1, U6.13, R_PU 2.2 k → VDD_1V8, 0 Ω link → I2CB_SCL (DNP) |
| `I2CA_SDA` | U1.13 (P0.05), U2.13, U5.6, U6.14, R_PU, 0 Ω link → I2CB_SDA (DNP) |
| `I2CB_SCL` | U1.10 (P0.30), U3.C1, R_PU 2.2 k → VDD_OPT |
| `I2CB_SDA` | U1.11 (P0.31), U3.C2, R_PU 2.2 k → VDD_OPT |
| `NPM_IRQ` | U2.8 (GPIO1), U1.7 (P0.02) |
| `ADPD_INT` | U3.C5 (GPIO0), U1.9 (P0.29) |
| `ADPD_GPIO1` | U3.C4, U1.5 (P1.15), TP |
| `ADPD_GPIO2/3` | U3.B1, U3.C3 → 100 kΩ to GND |
| `BMI_INT1` / `BMI_INT2` | U6.4 → U1.8 (P0.28) / U6.9 → U1.4 (P1.13, optional) |
| `TMP_ALERT` | U5.3 → U1.6 (P0.03), 10 kΩ → VDD_1V8 (DNP) |
| `TMP_ADD0` | U5.4 → GND |
| `BMI_CSB` | U6.12 → VDD_1V8 |
| `BOOST_EN_MCU` | U1.2 (P1.11), R25 10 kΩ |
| `BOOST_EN` | R25, U4.3, Q2.3, 100 kΩ → GND |
| `BOOST_SW` | U4.2, L2.1 |
| `VLED` | L2.2, U4.5, C_VLED ×2–3, D1.2, D1.5, D2.2, D2.5, 1 µF at each LED |
| `VSEL` | U4.4, R_VSEL 22.6 k → GND |
| `LED1A` | U3.A5 → D1.3 (LED#1 green K) |
| `LED1B` | U3.B4 → D1.4 (LED#1 red K) |
| `LED3A` | U3.A3 → D1.1 (LED#1 IR K) |
| `LED2A` | U3.A4 → D2.3 (LED#2 green K) |
| `LED2B` | U3.B3 → D2.4 (LED#2 red K) |
| `LED4A` | U3.A2 → D2.1 (LED#2 IR K) |
| `LED3B`, `LED4B` | U3.B2, U3.A1 — NC |
| `PD1_A…PD4_A` | PDn anode → U3.F4 (IN1), G4 (IN2), F3 (IN3), G3 (IN4) |
| `VC1` | PD1–4 cathodes, U3.F5, 1 µF to AGND |
| `VREF` | U3.E5, 1 µF to AGND |
| `ECG_E1` | contact (back) → TVS → R 680 k → `IN5` (U3.F2); same node → 25 k + 2×100 pF series → `IN7` (U3.F1) |
| `ECG_E2` | contact (top) → TVS → R 680 k → `IN6` (U3.G2); same node → 25 k + 2×100 pF → `IN8` (U3.G1) |
| `ECG_C` | 470 pF C0G between IN5 and IN6 (U3.F2–G2) |
| `ECG_E3` | contact (back) → TVS → 2×100 pF series + 25 k → `VC2` (U3.G5) |
| `QSPI_CSN` | U1.17 (P0.12), U7.1, 10 kΩ → VDD_FLASH |
| `nRESET` | U1.21 (P0.18), TC2030 nRESET pad, test pad (no other connection) |
| `QSPI_SCK` | U1.20 (P0.19), U7.6 |
| `QSPI_IO0` | U1.19 (P0.21), U7.5 |
| `QSPI_IO1` | U1.18 (P0.23), U7.2 |
| `QSPI_IO2` | U1.26 (P0.22), U7.3 |
| `QSPI_IO3` | U1.27 (P1.00), U7.7 |
| `MOTOR_GATE` | U1.3 (P1.10) → 100 Ω → Q1.G, 100 k → GND |
| `MOTOR_N` | Q1.D, M1−, flyback diode anode |
| `BTN_N` | U2.15 (SHPHLD), Q2.6, TP20 |
| `RST_PAD` | J4 (dock contact), TVS5, R27 1 kΩ |
| `RST_G` | R27, Q2.2, R28 100 kΩ → GND |
| `NTC` | U2.18, RT1.1 (RT1.2 → GND) |
| `LED_R/G/B` | U2.25 / U2.26 / U2.27 → RGB cathodes |
| `SWDIO`, `SWCLK` | U1.32, U1.31 → TC2030 pads |
| `USB_DP/DM` | U1.24, U1.23 → test pads |
| `DBG_TX/RX` | U1.15 (P0.07), U1.16 (P1.09) → pads |
| `NC` / test pads | U1.35, U1.36 = NC; U2.7, U2.9–11 = test pads |


## 6. Power budget

> **Upper bound only** — datasheet idle/typical numbers; real firmware typically costs ≈1.5–3× more (realistic range and the "must measure on hardware" caveat are stated after the output below).

Method and caveats:
* Every 24 h is split into sleep (8 h), workout (0–2 h at 100 Hz green) and awake. Loads on the 1.8 V rail are summed in µA at 1.8 V and referred to the battery through the nPM1300 BUCK1 efficiency curve [DS-fig npm1300 p.58 Fig.28]; the LED anode charge goes through the TPS61299 (η 0.88 [EST]); motor and RGB are direct on VSYS; PCM and self-discharge are battery-side.
* nRF currents are **LDO-mode** figures from the 2017 preliminary OPS (supply-voltage independent because REG1 is a series regulator). The Holyiot module may or may not have DC/DC inductors (R6); DC/DC at 1.8 V would give ≈ 0.8× (shown as a sensitivity).
* The ADPD LED power is anchored to the datasheet (Table 2: 10 µA VDD, 30 µW total at 100 nA/mA CTR p.3; Fig.11: 36–400 µW for 78–92 dB SNR at CTR 150, 4 V p.13) and **scaled by CTR**. The CTR for dark skin (30 nA/mA green) is my assumption — it is the dominant uncertainty, hence the sensitivity table.
* Usable capacity = 90 % of nominal [EST]. 290 mAh LiHV assumes the same voltage window shape and a 4.35 V-rated PCM that I have not verified exists (R4).

```
Average-current / battery-life model for the DIY screenless fitness band.
DC/DC for nRF: False (LDO-mode numbers).  CTR_dark (nA/mA): {'green': 30.0, 'red': 75.0, 'ir': 100.0}
Boost anode 4.0 V, Vbat(avg) 3.8 V, usable fraction 0.90

uA @ battery (24 h mean)           light     typical       heavy
nRF52840 (sleep+RAM+RTC)             1.1         1.1         1.1
nRF BLE conn+adv+sync                4.1         7.8        18.4
nRF PPG/IMU/ECG CPU+I2C              3.2        10.9        11.9
ADPD4101 AFE (1.8 V)                 5.6        15.5        18.2
LED via TPS61299                    15.2        42.2        49.4
BMI270                               7.2         7.9         9.0
TMP117                               0.2         0.2         0.2
Flash W25Q128JW (gated)              0.1         0.3         2.1
board leakage/TVS                    0.2         0.2         0.2
nPM1300 Iq/overheads                 3.7         6.7         9.0
Motor (ERM)                          4.3        13.0        52.1
RGB LED                              0.2         0.5         1.7
Battery PCM                          3.0         3.0         3.0
Cell self-discharge                 10.4        10.4        10.4
TOTAL (250 mAh cell)                58.5       119.7       186.8
TOTAL (290 mAh LiHV)                60.2       121.4       188.4

Battery life, 250 mAh [d]          160.3        78.3        50.2
Battery life, 290 mAh [d]          180.7        89.6        57.7
  (ideal 100 % cap, 250) [d]       178.1        87.0        55.8
Practical x1.5 on active [d]       119.0        56.5        38.0
Practical x2.0 on active [d]        94.6        44.1        30.6

[light] spot HR by day (10 % duty), continuous green at night, no workout
    1.8 V rail load 39 uA, buck eff 85 %, ADPD VDD 10.1 uA, LED anode avg 12.6 uA
[typical] 25 Hz green 24 h, red/IR 10 % of night, 45 min workout @100 Hz
    1.8 V rail load 79 uA, buck eff 86 %, ADPD VDD 28.1 uA, LED anode avg 35.2 uA
[heavy] 2 h workout/day @100 Hz, red/IR 25 % of night, live HR stream (0.5 s CI), 6 ECG
    1.8 V rail load 111 uA, buck eff 86 %, ADPD VDD 33.1 uA, LED anode avg 41.2 uA

Sensitivity: days @250 mAh vs dark-skin optical penalty (CTR multiplier on all colours)
CTR x                light     typical       heavy
2.00 (grn 60)        184.0        95.0        57.8
1.00 (grn 30)        160.3        78.3        50.2
0.50 (grn 15)        127.4        57.9        39.7
0.25 (grn 8)          90.4        38.1        28.0

If module has DC/DC (nRF factor 0.80):  light 165.6 d  typical 81.3 d  heavy 52.2 d

CVLED sizing, ADPD Eq.(1): C = t_pw*I_max / (VLED_min - (VFB_max + Vcomp))   [DS adpd p.17]
  2 green @100 mA, 3 us, 1 pulse         C_min =  1.87 uF, x8 pulses margin =  15.0 uF, /0.5 X5R derate =  30.0 uF
  2 green @ 50 mA, 20 us float pulse     C_min =  3.85 uF, x8 pulses margin =  30.8 uF, /0.5 X5R derate =  61.5 uF
  IR 2x@100 mA, 3 us                     C_min =  0.30 uF, x8 pulses margin =   2.4 uF, /0.5 X5R derate =   4.8 uF
  VFB_max of SFH7016 green @100 mA is read from OSRAM graph only roughly (3.3 V assumed [EST]); Vcomp 0.3 V [DS adpd p.13 Fig.6]
```

> **2 Jan 2027:** `power_budget.py` now prints **142 / 71 / 49 days** (light / typical / heavy), not the 160 / 78 / 50 in the table above. It now uses the radio settings the firmware really uses (30 s fast advertising, then about 1 s; 180-210 ms idle connection with latency 4) and counts the new 680 kΩ resistors R29/R30 (about 12 µA while the light sensor runs). The radio part was checked against Nordic's Online Power Profiler. The notes below still apply: these are upper bounds.

> **27 Dec 2026:** the LED line in §6 is also too low. The firmware drives the green LEDs until the signal fills a quarter of the ADC range, about 151 µA on average at 30 nA/mA against 31 in the model. With that, a typical day gives 36 days (model), **19–25 days** with the usual ×1.5–2 (last table of `power_budget.py`).

> **Read this first: the §6 results are an *upper bound* on battery life.** `power_budget.py` is built from datasheet idle/typical currents and an idealised duty cycle. Real firmware will cost more: raw-data logging to flash, higher PPG/IMU sample rates, frequent BLE sync with connection-parameter renegotiation and retries, algorithm compute, sensor re-tries, and the unmodelled module internals (R6). A realistic range is **≈1.5–3× the modelled average current** (e.g. typical use ≈ 180–360 µA instead of ≈ 120 µA), i.e. roughly **50–100 d light / 25–55 d typical / 15–35 d heavy** on the 250 mAh cell instead of 160 / 78 / 50 d. This is an estimate, not a measurement: **it must be measured on real hardware** (current-profiler on the battery rail over a full day of the real firmware) before any battery-life claim is made.

Reading the numbers: with the datasheet-derived model the band lasts **≈160 / 78 / 50 days** (light / typical / heavy, 250 mAh), but real firmware, connection-parameter renegotiation and sensor retries usually cost 1.5–2× the active currents, so plan for **≈ 95–120 / 44–56 / 31–38 days** ("Practical" rows). The two big drivers after the PPG are the LED (optical penalty on dark skin) and the vibration motor in the heavy case. Cell self-discharge (≈10 µA at 3 %/month) and the PCM (3 µA) are a fixed 13 µA floor — 22 % of the *light* budget.

## 7. Risks and open questions

Ranked by how likely they are to cost a respin or the whole battery-life claim.

1. **R1 – Optical signal on dark skin (largest risk, drives both accuracy and ≈ 30–40 % of the typical budget).** The CTR numbers are assumptions. Mitigation designed in: 4 PDs (13 mm²), 2 LEDs fired together, float mode, red + IR fall-back, boost + big CVLED, VC1/VREF decoupling. Validate with a bench rig on real skin before freezing the optical island geometry; if CTR < 10 nA/mA green is not viable → rely on red/IR + float mode.
2. **R2 – ADPD LED-pin overvoltage / headroom.** Pin limit 3.6 V [DS adpd p.4]; 4.0 V anode was expected to keep off-state IR/red cathodes ≤ ≈ 3.2 V (**fixed with R29/R30, 2 Jan 2027, note at the top**), but (a) TPS61299 passes VIN through when VIN > VOUT (VSYS = 5 V on the dock) → the anode can reach 5 V; (b) with LiHV (4.35 V) pass-through also reaches 4.35 V. FW rule: `BOOST_EN` low whenever VBUS is present or ADPD is unpowered; consider the NPN protection transistor of Fig.21 [DS adpd p.17] (footprints on the six LED nets, DNP) if the bench shows the cathode floating above 3.6 V.
3. **R3 – Battery PCM interactions.** (a) PCM over-discharge release at 3.5 ± 0.05 V, cut at 3.0 ± 0.1 V [DS battery p.7] → a flat cell needs the charger to lift it (nPM1300 needs a "detected" battery; verify the trickle path through the PCM). (b) PCM over-charge detect 4.28 ± 0.05 V; the nPM1300 4.20 V termination leaves only 30–80 mV margin. (c) PCM quiescent 3 µA typ / 7 µA max is 5–12 % of the light budget. (d) Charge window 0–45 °C — the NTC thresholds must be set to 45 °C, not the 60 °C default.
4. **R4 – 290 mAh LiHV.** The PCM and cell are unspecified; a 4.35 V cell needs a 4.40 V-class PCM (the supplied PCM trips at ≈ 4.28 V), VTERM 4.35 V (nPM1300 allows to 4.45 V [DS npm1300 p.149]), and the LED boost passes 4.35 V through. Not designed in beyond the numbers.
5. **R5 – Rail tolerance.** BUCK1 ±5 % → 1.71–1.89 V [DS npm1300 p.49], hysteretic ripple 50 mVpp (p.49); ADPD supply max 1.9 V, flash 1.95 V, TMP117/nRF min 1.7 V. Margins are ≤ 10 mV. Typical accuracy is far better, but add a ferrite/0 Ω + RC at the ADPD island, scope the rail, and force PWM mode during ECG sampling if hysteretic ripple shows up in the data.
6. **R6 – Holyiot module unknowns** (no schematic in the PDF): 32.768 kHz crystal present? DC/DC inductors (DCC) fitted? decoupling? module ground pads under the body? The nRF numbers assume LDO mode and a LFXO. Ask the vendor or probe a sample. Also the module is 22.3 × 15.5 mm with a 5.5 mm antenna strip — it dominates the board size and constrains the band mechanics.
7. **R7 – Assembly.** ADPD4101 and nPM1300-WLCSP are 0.4 mm-pitch WLCSP (ADPD: 33-ball, ≈ 2.1 mm [DS adpd p.1/100]) → needs a fine-line 4-layer board and reflow; module inner LGA pads (38–55) are unusable by hand (I avoided them); TPS61299DRL and TMP117 WSON are hand-feasible; BMI270 LGA-14 needs hot-air/reflow.
8. **R8 – ECG front end.** 2 × 680 kΩ + 470 pF (500 kΩ in the datasheet) follows the dry-electrode example, not a proven wrist single-lead design; the 3-electrode lead-off needs the third (back) contact. TVS leakage and board contamination (sweat) directly add error current — specify ≤ 10 nA leakage, add guard ring / conformal coat. Datasheet gives no ADPD current for ECG mode (I used 100 µA [EST]; spot checks only).
9. **R9 – nPM1300 specifics.** LED outputs are on/off 5 mA sinks (D5); SHPHLD wake needs the button (D6); VBUS limit resets to 100 mA on every plug-in until the host writes 500 mA — charging 124 mA + system load can exceed 100 mA briefly; the linear charger dissipates up to (5 V − 3 V)·124 mA ≈ 0.25 W at deep discharge → set die-temperature stop (DIETEMPSTOP) and keep the dock charge time short. VBUS is also exposed to sweat on the pogo pins: energise VBUS only when the dock is detected; consider gold plating.
10. **R10 – Magnetic pogo polarity.** I assumed keyed magnets; if reversible, replace the Schottky by an ideal-diode FET (nPM1300 VBUS abs min −0.3 V [DS p.17]).
11. **Other open questions:** exact ERM part (current 75 mA is an estimate); RGB LED Vf vs VSYS headroom (blue/green need ≥ 0.5 V above Vf at low battery, VLEDn min 0.5 V [DS npm1300 p.81]); whether a second I2C bus is worth two GPIOs (the 0 Ω links make it reversible); TMP117 placement vs. enclosure; antenna detuning by the body and steel contacts (measure return loss on the real mechanics); IMU position relative to the motor (vibration couples into the step counter).


## 8. Schematic status (2026-12-21, first pass)

* Project: `band-hw/kicad/band.kicad_pro` (KiCad 10.0.9, per-user flatpak). Generated by `kicad/gen/gen_schematic.py` (stdlib only; re-run to regenerate, edit the script not the .kicad_sch). Root `band.kicad_sch` + 6 sheets: power, mcu, optical, sensors, memory, ui. Inter-sheet nets are global labels.
* ERC: **0 errors / 0 warnings** (`kicad/erc_report.rpt`); netlist `band.net` / `band.xml`; plots `band_schematic.pdf`, `plots/*.svg`. Passing ERC only proves connectivity consistent with section 5, not that section 5 is right. Layout of the sheets is mechanical (labels on pin ends, no wires) and untidy.
* Custom symbols (band.kicad_sym): nPM1300_QFN32 (checked vs DS Table 35), YJ-18039 (edge pins 1-37, checked vs Holyiot pin table), ADPD4101 (checked vs DS Table 13), SFH7016, SFH2703, plus generic blocks. Custom footprints (band.pretty): Holyiot module, ADPD4101 WLCSP-33, SFH7016, SFH2703, nPM1300 QFN32.
* **Needs human verification:** (1) Holyiot footprint (corrected 27 Dec 2026 to the printed dimensions, pads 33-36 left out, see FOOTPRINTS.md; check a real module), inner pads 38-55 omitted; (2) nPM1300 QFN32 footprint assumes standard pin-1 corner/CCW numbering and estimated pad size (EP 3.5x3.5 is from DS); (3) ADPD4101 footprint: ball pitch/array from DS p.100, top-view mirroring and pad diameter assumed; (4) SFH7016 pad geometry read off the DS drawing; (5) TMP117 and W25Q128JW exposed pads are not in the symbols (net/GND choice not decided); (6) RGB LED, motor FET, pogo, battery, button footprints/pinouts are generic placeholders; (7) standard footprint names exist in the KiCad libs but their pinouts were not compared with the datasheets; (8) C0G/voltage ratings etc. exist only in value text.
* Not drawn: optional 0 ohm/ferrite into the ADPD supply island, DNP NPN LED protection of Fig.21, 3D models.

## Footprint verification + live BOM pricing (status 2026-12-22)

* Footprints re-checked against the datasheet package/land-pattern drawings; details and remaining doubts in `FOOTPRINTS.md`. Fixed: ADPD4101 ball array (it is not centred; true edge offsets), SFH7016 land pattern (was the package terminals), BMI270 (Bosch landing pattern instead of the larger KiCad stock pads), TMP117 (TI land pattern, thermal pad unsoldered), Holyiot edge pads (pitch/pin-1 offset rescaled, inner LGA 38-55 documented on F.Fab), nPM1300 pad centre. Placeholders replaced by real parts: RGB LED Everlight 19-237 (pinout 1 R / 2 A / 3 G / 4 B), motor FET AO3414 (G-S-D), button C&K PTS810, flash now W25Q128JW**SIQ** (SOIC-8 208 mil). ERC: 0 errors, 0 warnings; netlist/PDF/plots re-exported.
* **Still unverified:** Holyiot module against a real part; ADPD4101 pad size (ADI gives no land pattern); TPD1E05U06 footprint approximated by D_0402; nPM1300 paste windowing; TPS61299 package not re-checked.
* **New finding:** the RGB LED's green and blue dice need ≈3.3–3.6 V; with the nPM1300 LED drivers' 0.5 V headroom they only light when VSYS ≳ 3.8–4.1 V (red works down to 3.0 V).
* Parts and where to buy them: [ORDER_LIST.md](../ORDER_LIST.md) and [make_it_real.md](../make_it_real.md).
