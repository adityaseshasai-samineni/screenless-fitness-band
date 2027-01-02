# DIY Band firmware (simulation) — `band-fw/app`

Firmware for the screenless BLE band on Zephyr v4.5.1 `native_sim/native/64`, with parts of the open-source
[loop0](https://github.com/Het-Bhavsar/loop0) firmware merged in (2026-12). **Nothing here has run on silicon.** The
drivers (ADPD4101, nPM1300, BMI270, TMP117, motor) are tested only against our own models of the chips, written from
the datasheets. It builds for both real chips (nRF52840 and nRF54L15). No number has been checked on a wrist.

The heart rate is ours (`lib/hr`, unchanged), from a recorded wrist stream by default. Phones see a standard BLE heart
rate sensor, as before, plus loop0's command service (logs, ECG, HRV, raw signals).

```
app/
  lib/hr/             our HR algorithm (C port of hr2.py), unchanged
  lib/loop0/          protocol, minute log, raw log, steps, ECG beats, HRV, sleep (Apache-2.0; NOTICE.md lists changes)
  lib/nsx-physiokit/  Ambiq's peak and HRV code, unmodified (BSD-3; SHA256SUMS)
  lib/arm_math/       plain-C stand-in for the CMSIS-DSP calls (no CMSIS module in this workspace)
  drivers/adpd4101.*  ADPD4101 over I2C: PPG, ECG, colour, low-light ladder with float LED mode
  src/band.*          fusion engine: contact gate, HR, HRV, steps, sleep, ECG beats, minute record. No OS calls
  src/front.*         LED supply (BOOST_EN), stop, fault recovery. No OS calls
  src/afe.*           recorded stream (default) or ADPD4101 glue (-DBAND_ADPD=ON)
  src/main.c          sensor thread -> 4 s queue -> processing thread (engine, logs, protocol, BLE)
  src/ble.c store.c nor.c   BLE services; minute log and raw log on flash
  drivers/{npm1300,bmi270,tmp117,haptic}.* bus.h   board drivers, plain C with bus callbacks
  src/board.*         power order, fault flags and retries, the BOOST_EN gate, motor. No OS calls
  src/hw_zephyr.c     Zephyr glue for it (CONFIG_BAND_HW): threads, interrupt, timers, pins from devicetree
  src/hw_stub.c       STUBS for the recorded-stream simulator (hw_sim.c: empty devices for -DBAND_HW=ON on native_sim)
  dts/bindings/ boards/diyband/band_a/   devicetree bindings; the nRF52840 board (pins from band-hw/DESIGN.md)
  test/               host tests (run_all.sh), chip models (chip_model.h, chips.h), desktop band for the SDK test
  boards/ *.overlay *.conf  flash partitions; simulator pins
../sdk/python/        loop0's Python SDK with our changes
```

## Build and test

```sh
./test/run_all.sh        # host tests, gcc with ASan/UBSan, about 30 s on 8 cores

cd .. && . .venv/bin/activate && export ZEPHYR_TOOLCHAIN_VARIANT=host
west build -p always -b native_sim/native/64 app -d build/band_console -- -DBAND_CONSOLE=ON
./build/band_console/zephyr/zephyr.exe -flash_in_ram      # per-window HR, summary, exits
west build -p always -b native_sim/native/64 app -d build/band_ble          # BLE, loops the stream
west build -p always -b native_sim/native/64 app -d build/band_adpd -- -DBAND_ADPD=ON   # I2C glue
west build -p always -b native_sim/native/64 app -d build/a_hw -- -DBAND_CONSOLE=ON -DBAND_HW=ON   # board drivers
```

The `-DBAND_HW=ON` build has no chips behind its emulated bus: it reports parts 0x07 (PMIC, accelerometer,
thermometer), keeps the LEDs off and runs on. `run_all.sh` also builds the driver and front tests with version B's
`-DADPD_PULSES=8 -DADPD_FLOAT_LED_WIDTH=20 -DADPD_FLOAT_TOTAL_MAX_MA=50`; the current caps can only be lowered.

The ADPD build has no chip behind its emulated I2C bus: it reports the front end as not working, keeps the LEDs off
and retries. To try the BLE build with a phone (needs the laptop's adapter; not run during the merge):

```sh
sudo systemctl stop bluetooth
sudo ./build/band_ble/zephyr/zephyr.exe -bt-dev=hci0 -flash_in_ram     # nRF Connect: "DIY Band"
sudo systemctl start bluetooth
```

## What changed for a phone
* Heart Rate, Battery and Device Information as before; 0x180D is still in the main advertisement. The loop0
  service UUID is in the scan response. Its command and event characteristics need an encrypted link (pairing).
* Pairings are now stored (settings on `storage_partition`). ATT MTU 247 is offered; event frames longer than the
  negotiated MTU - 3 are dropped.
* Protocol 6 (loop0 had 5): command RAW_RECORD (16), event COLOR (43), stream bit COLOR (8), flag LOW_SIGNAL (128),
  RAW_INFO has `recording`. Flag WORN means "an accepted heart rate". Raw pages have magic `SRW2`.
* No SpO2 is computed or shown. COLOR gives raw counts.

## Bluetooth power (`src/ble_policy.h`, values and reasons there)
* Advertising: 30-60 ms for 30 s after boot, a disconnect, or the dock being plugged or unplugged (the band has no
  button), then every 1022.5 ms until a phone connects.
* Connected and idle (from 10 s after connecting): 180-210 ms, peripheral latency 4, timeout 6 s.
* While a log or raw download, any loop0 live stream or an ECG is active, and 5 s after: 15-30 ms, latency 0.
  A phone app that leaves a stream on keeps the fast link and drains the battery. The standard Heart Rate
  notifications stay on the idle link.
* The phone decides: it may refuse or change these. Host-tested only; not checked against any phone.

## Results

**HR algorithm** (unchanged): C vs causal Python, 357/357 and 152/152 windows within 1 bpm (100 %).
**Console build**: per-window output identical to the firmware before the merge: 147 windows, 89 reported,
MAE 8.80 bpm all / 6.72 bpm reported.

**Engine on the whole DaLiA S4 recording** (357 windows, against chest ECG):

| input to the engine | all windows | accepted | accepted MAE | HRV stage: minutes accepted, mean-HR MAE |
|---|---|---|---|---|
| as replayed (no DC, no contact gate) | MAE 4.80 bpm | 84 % | 3.63 bpm | 7 of 11 (5 inverted), 1.26-1.34 bpm |
| as a sensor would (DC added, gate on) | MAE 4.80 bpm | 49 % | 2.04 bpm | 8 of 11 (5 inverted), 1.13-1.34 bpm |

The DC level (10000, about 0.4 % perfusion) is an assumption: the recording has none. HR is the same with the light
inverted; the HRV stage is not (it expects light to fall with more blood). There is no reference for RMSSD.

**Two light channels.** The ADPD measures photodiodes 1+3 and 2+4 separately, and `hr.c` gets both (`HR_NCH=2`; the
built-in one-channel stream is given to both). On SPC TEST_15 (hard exercise, 152 windows, against chest ECG):

| input | all windows | accepted | accepted MAE |
|---|---|---|---|
| engine, both channels, after a made-up still minute | 2.43 bpm | 70 % | 1.49 bpm |
| engine, both channels, no still minute | 2.38 bpm | 72 % | 1.75 bpm |
| `hr.c` alone, first channel only | 28.84 bpm | 40 % | 23.33 bpm |
| `hr.c` alone, sum of the channels | 2.71 bpm | 80 % | 2.00 bpm |

This is one recording. The gate, HRV, the raw log and the PPG stream
use the sum of the two channels.

**Contact gate** (`src/band.c`). `hr.c` alone reports confidence >= 0.5 on 70-97 % of windows of pure noise. With light
that has a DC level, a window counts only if: perfusion is in range; while still, the band-passed light repeats at the
reported beat length (autocorrelation >= 0.45), twice in a row; while moving, that was shown before and the band has
stayed on since. "On" has no time limit. It ends when the light level changes by more than 2x, perfusion leaves its
range, or three still windows in a row show no periodic pulse. Made-up signals, 10 seeds x 10 minutes each:

| case | let through |
|---|---|
| flat line, noise or drifting light on a table, noise shaken or carried, flicker shaken | 0 to 3 of 2970 windows |
| still wrist, perfusion 0.2-0.5 %, noise 0.25 / 0.5 of the pulse height | 99.7 % / 89.5 %, error about 0.5 bpm |
| noise as large as the pulse | 2 % (hr.c alone is right here: the gate is too strict) |
| an hour of movement after a still minute | 100 %, error 1.2 bpm |
| taken off while shaken, light level x0.3 or x3 | gone within 12 s |
| taken off at exactly the same light level and shaken without a pause | 59 of 300 (known hole) |

Known holes: a **periodic** flicker on a still band passes; the autocorrelation cannot tell it from a pulse. Heart
rate during exercise appears only after two still windows since the band was put on.

**Gaps.** Two samples more than 47 ms apart count as lost: HRV starts again. `hr.c` has no clock, so after a short gap
it joins the two ends (one window can be disturbed); after more than 1 s the engine restarts it.

**ADPD driver on the model**, skin 0.001-3 uA/mA: the ladder settles, no oscillation in a sweep, normalised output
within 3 % (2.2 % worst, in float mode). Float mode only below about 0.0017 uA/mA.

**Raw recording** is off until commanded. Light and motion take 340 bytes/s: **12 h** fit in 14 MB.
**Minute log**: 2 MB = 104 448 records, about 72 days.

## Board drivers (`CONFIG_BAND_HW`)
All traffic with the nPM1300, BMI270 and TMP117 is in one "board" thread (every 31 ms); the sensor thread only reads
what it left, so a part that does not answer cannot block it. A missing part sets a bit (`hw_faults()`, printed, and
`SENSOR_FAULT` to the phone) and is tried again after 1, 5, 30, then every 60 s.

| part | what the driver does |
|---|---|
| nPM1300 | charger 124 mA, 4.20 V (4.10 V warm), NTC 0/10/45/45 degC (Table 13 codes), 500 mA input, die stop 90 degC; settings read back at start and every 5 s; VBUS interrupt on GPIO1; LOADSW1 (ADPD) and LOADSW2 (flash); LEDs red = charger error, green = charging; ship mode (`board_shutdown`, nothing calls it yet). No ID register: "right chip" = settings read back |
| battery % | from voltage and a generic curve: **expect +-15 to 20 points**, worse in the middle. No coulomb counting. 0 until the first reading |
| BMI270 | Bosch configuration file from the Zephyr tree (Apache-2.0, 328 bytes), 100 Hz low power, +-8 g, FIFO; mean of each tick. Axes `axis-order = <2 1 (-3)>`: **bench check: flat, skin side down, z = +1 g** |
| TMP117 | one-shot, 8 averages, every 10 s; a value older than 25 s, or after an error, is no value (0 in the log) |
| flash | W25Q128JW on QSPI: 2 MB minute log + 14 MB raw log, deep power-down when idle, started after LOADSW2 closes. Not retried if that fails |
| motor | <= 400 ms; waits for the LEDs to be off and no flash erase; PWM duty at most 60 % (version B 50 %) and 3.6 V equivalent, soft start over 60 ms; at most 50 % below 3.65 V on the battery, no buzz (alarm included) below 3.5 V; off on a PMIC fault; its own timer switches it off. A buzz asked for during an ECG is dropped after 2.5 s |

**Start-up:** BOOST_EN and motor low, PMIC (interrupt, charger, LOADSW2), flash driver, then the ADPD: LOADSW1,
5 ms, initialise, boost. **Shut-down:** boost and motor low, LEDs off, LOADSW2 and 1 off, ship mode (refused on the
dock). Stopping the front end and flushing the logs first is the caller's job.

## Safety rules in the code
* `BOOST_EN` (LED supply) is high only if the front end asks, LOADSW1 is confirmed on, the PMIC said "no VBUS" less
  than 200 ms ago, `NPM_IRQ` is low, and (nRF52840) `USBREGSTATUS` sees no VBUS. **Unknown = off.**
* The `NPM_IRQ` interrupt drives the pin low itself: no I2C, thread or mutex in the path. A 50 ms timer closes the
  gate on stale knowledge; register polling every 31 ms is the backup.
* On the models, plugging in at every bus transfer and tick of an LED start: 0 us with the interrupt, <= 4.4 ms if the
  edge is lost (line level), <= 37 ms by register polling alone.
* **Worst case on hardware is not bounded by software.** Add: the nPM1300's own time from VBUS to the event (no figure
  in the datasheet); interrupt latency (microseconds, but the CPU halts during an internal flash page erase, about
  85 ms, when a pairing is stored); a hung or halted CPU leaves BOOST_EN as it was. **Only a hardware interlock**
  (e.g. a transistor from a VBUS divider pulling BOOST_EN low) closes this. Recommended for the next board.
* A failed transfer, or 2 s of powered LEDs without a sample: LEDs off, supply cycled, re-start after 1, 5, 30, then
  every 60 s.
* Green <= 100 mA per LED, red and infrared <= 50 mA, <= 400 mA total, float mode <= 50 mA total (compile-time).
* ECG refused and stopped on the dock and on a fault; 60 s cap.

## Memory (64-bit host build; the 32-bit target differs a little)
`band_t` 79 744 B (of it `hr_t` 23 292, `lp0_hrv_t` 54 688), raw log state 5 520 B, sample queue 12 288 B, stacks:
main 8 KB, sensor 4 KB. Application data + bss about 109 KB (`size app/libapp.a`), plus Zephyr and the Bluetooth
stack: inside the nRF52840's 256 KB, but not measured on it.
**Sensor stack**: native_sim cannot measure Zephyr stacks. From `-fstack-usage` on x86-64 our deepest chain is about
0.5 KB, before the I2C driver and printk; 4 KB should leave over half free. Measure with the thread analyser on hardware.

## Not done / limits
* **Builds for both real chips, never run on one** (nRF52840: about 245 KB flash, 163 KB RAM; nRF54L15: 250 KB,
  162 KB). Stacks (board 2 KB, sensor 4 KB) and current are unmeasured.
* Ship mode has no trigger. SW1 is not fitted (band-mech/MECH.md), so no long-press reset.
* BMI270 INT1 and TMP117 ALERT are not used. Accelerometer current at 100 Hz low power was not measured.
* Flash started once at boot; if the PMIC was missing then, no logs until a reboot.
* Termination: cell 4.200 +- 0.020 V, charger 4.20 V +- 1 %, protection board trips at 4.23 V at the lowest. The
  margin can be zero; `term-millivolt = <4150>` in `band_a.dts` if it trips on the bench.
* Contact gate not changed: numbers in `DRIVER_STATUS.md`. A steady flicker on a still band still passes.
* BLE build compiles; not run against an adapter.

## Open datasheet points (ADPD4101 Rev 0)
* Same charge per count assumed with and without the band-pass; it sets the output step when the ladder enters float.
* `MOD_OFFSET` assumed to count from the end of the preconditioning (equal float times).
* Data-ready polarity on GPIO0 assumed active high.
* In PPG slots `VC2_SEL` = VDD (as loop0): VC2 drives electrode E3, which touches skin, to a DC level while the other
  electrodes float. Check this is acceptable.
* ECG `INTEG_OFFSET` kept at the datasheet example 0x01A0 (its formula gives 0x0198).
* `band-hw/DESIGN.md` says `INP12`/`INP34` = 0111 (all four photodiodes into channel 1); the firmware uses 0101
  (0x0055, two per channel) as asked.
* nPM1300: discharge current full scale taken from the text on p.100 (limit x 0.836 = 836 mA; Zephyr's driver uses
  1.12 A): affects the reported current only. GPIO interrupt output polarity not stated; assumed active high.
* BMI270: read-out through the FIFO with advanced power save on follows p.41; over-read value 0x8000 from p.38.
* `BOOST_EN` settling 10 ms: our assumption (TPS61299 soft start about 1.3 ms, plus the 32 uF ramp).
* Touch threshold (2000 counts) is loop0's estimate.
