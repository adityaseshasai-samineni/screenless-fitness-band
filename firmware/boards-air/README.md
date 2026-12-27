# Board `band_air/nrf54l15/cpuapp` (version B)

    west build -b band_air/nrf54l15/cpuapp app -d build/b_air -- -DBOARD_ROOT=$PWD/boards-air

`CMakeLists.txt` in the board folder sets ADPD_PULSES=8, ADPD_BURSTS=2 (a second burst only when the signal is weak), ADPD_FLOAT_LED_WIDTH=20, ADPD_FLOAT_TOTAL_MAX_MA=50.

## Checked
Builds with the ARM toolchain (27 Dec 2026): 248 KB flash, 162 KB RAM. Never run on a chip.

## Open before first flash (not fixable from here)
1. (Fixed 27 Dec) native_sim-only options are now in `app/ble_sim.conf` and `app/console_sim.conf`.
2. (Fixed 27 Dec) Motor duty: `HAPTIC_MAX_DUTY=50` is set in the board CMakeLists.txt.
3. `drivers/npm1300.c` settings for a 32 mA / ~35 mAh cell: check NTC and termination against the chosen cell.
4. Flash CS (P2.05) is driven high by the SPI driver while LOADSW2 is off: it back-feeds VDD_FLASH through the 10 k.
   Hold it low or disconnected until the switch is on. Same care for I2C_B pins when LOADSW1 is off.
5. The nRF watchdog (`wdt31`) is on and fed (src/guard.h). The nPM1300 timer watchdog is not used. The board has a hardware LED cutoff since 27 Dec 2026 (LAYOUT.md); pins unchanged.

## Pin check
Sources: Ezurio BL54L15 datasheet v1.8 (reproduces Nordic's pin table; clock pins P0.03, P0.04, P1.03, P1.04,
P1.08, P1.11, P1.12, P2.01, P2.06), Zephyr v4.5.1 nRF54L15 boards and dtsi. Nordic's own product specification
could not be read as text here.
* SCL on P1.11 / P1.12 and SCK on P2.01 are clock pins. SDA on P1.13/P1.14 as in Nordic's own boards (one Nordic
  text reportedly asks for clock pins on both: not confirmed).
* TWIM20/21 and PWM20 on port 1, UART30 on port 0, SPIM00 on the dedicated port 2 pins: allowed.
* GPIO levels follow VDD (1.7-3.6 V); VDD_1V8 is inside it.
* Wake sources are on P0 / P1 (both have GPIOTE); none on P2.
* P1.09-P1.12: a DevZone note reports higher emissions on early silicon; check the module's chip revision.
* LFXO: module asks 19 pF, maximum is 18 pF. HFXO 15 pF is the DK value, not the module maker's.
