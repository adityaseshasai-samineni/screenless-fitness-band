# Version A drivers and case fit: progress (27 Dec 2026)

Backup before this work: `band-fw/app-before-drivers-2026-12-27.tar.gz`. Nothing here has run on silicon.

## Done
1. Portable drivers `drivers/{bus.h,npm1300,bmi270,tmp117,haptic}`, board logic and BOOST_EN gate `src/board.c`,
   chip models `test/chips.h` + `test/test_board.c` (in run_all.sh). All tests pass.
2. Zephyr glue `src/hw_zephyr.c` (CONFIG_BAND_HW / -DBAND_HW=ON), bindings `dts/bindings/`, `front.c` supply and
   motor-hold hooks, erase interlock in store.c. native_sim builds: console, BLE, ADPD, HW, HW+ADPD compile;
   console output byte-identical to the backup.

3. nRF52840 board `boards/diyband/band_a/`: devicetree processed (pins decoded) and Kconfig merged; no compile
   (no hal_nordic / CMSIS / ARM toolchain). The 12 Kconfig warnings are all "module not present".
4. ADPD overrides for version B; driver and front tests run for both sets (run_all.sh: driver_b, front_b).
   test_front: supply switch, power cycle, motor hold. All pass, about 30 s.
5. band.c weak points: tried, NOT changed (see below).

6. Case fit (band-mech/pod.py rev 4, MECH.md): board set to 0.8 mm (backup in band-hw/kicad/work/bak/
   pre_mech_2026-12-27), fab/band.step and gerber zip re-exported, SW1 not to be fitted, flash clearance 0.04 mm.
7. README.md updated.

## To do
Nothing further planned; open points are listed in README.md and MECH.md.

## band.c gate experiment (synthetic scenes of test_band.c plus test_recording's real PPG)
| variant | noise = 0.75 / 1.0 of pulse let through | off-wrist false of 17820 | recording "as the sensor" |
| 0.45, 8 s (kept) | 21 % / 2.1 % | 2 | 174 windows, 2.04 bpm |
| 0.40, 8 s | 36 % / 7.1 % | 10 | 176, 2.02 |
| 0.35, 8 s | 54 % / 17 % | 20 | 188, 2.50 |
| 0.35, 16 s ring | 61 % / 10.5 % | 4 | 175, 2.30; removal noticed after 14 s instead of 6 |
No variant is better on the real recording without costing something. Steady 1.2 Hz flicker on a still band passes
100 % (amplitude 400 and 2000 counts) in all; periodicity cannot tell it from a pulse. Likely fix (not done): an
LED-off slot in the ADPD: a rhythm that stays with the LEDs off is room light.

## Decisions
- Own drivers: Zephyr's bmi270/npm13xx are tied to the sensor/MFD APIs, give no control over the VBUS-to-BOOST_EN
  path and cannot run in host tests. Only Bosch's blob is taken from the Zephyr tree
  (`bmi270_config_file_max_fifo`, Apache-2.0, 328 bytes).
- All I2C_A traffic in one "board" thread (31 ms); sensor thread only reads cached values.
- BMI270 axes: chip X = +y of the pod, chip Y = +x, chip Z = -z (datasheet p.144 + placement U6 bottom, rot 180):
  axis-order <2 1 (-3)>. BENCH CHECK: flat, skin side down, must read z = +1 g.

## Crash and hang recovery (27 Dec 2026)
`src/guard.[ch]` (tested by `test/test_guard.c`) and `hw_zephyr.c`: watchdog 8 s, fed by the board thread only if the board (2 s), sensor (10 s) and main (20 s) threads have reported; 60 s allowed at boot. `k_sys_fatal_error_handler` drops BOOST_EN and reboots. Stack guards are on. The reset cause is printed at boot. Never run on a chip: test by blocking each thread once.

## Quiet periods, temperature, second light burst (27 Dec 2026, later)
- `src/quiet.h`, `afe_quiet_us()`, `prog()` in store.c: flash is programmed one 256-byte page at a time, each started right after a measurement so that a typical program (0.8 ms) ends before the next. The 3 ms worst case is not covered. Timing comes from the front end's data-ready edge.
- During an ECG: no bulk download, no clean-up erases; a new raw block is opened before the finger lands (`lp0_raw_reserve`). NOT covered: 64 KB erases during plain heart rate (150 ms typical, about every 3 minutes while raw recording is on), a minute-log sector erase that happens to fall into an ECG, and radio timing (the Bluetooth controller decides).
- The motor needed nothing new: the light is stopped before it runs, and a buzz during an ECG waits and is then dropped.
- Skin temperature: none on the dock and for 15 minutes after (`BOARD_TEMP_SETTLE_MS`, a guess). "Read just before an LED burst" is not possible: one reading takes 125 ms, a burst comes every 31 ms. The LED heat is estimated far below 0.1 C.
- `ADPD_BURSTS` (Air: 2): twice the light when the signal is weak, added up by the chip (block sum, p.20). Bench check: data-ready must come once per 32 Hz sample, not once per burst.
- Tests: test_quiet.c new; driver, board and raw log extended; all 16 groups pass. Both ARM builds and four native_sim builds compile. Backup: `band-fw/bak_quiet/`.
