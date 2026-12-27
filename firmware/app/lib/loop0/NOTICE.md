# Code taken from loop0

Origin: https://github.com/Het-Bhavsar/loop0
Copyright 2026 Het Bhavsar. Licence: Apache-2.0 (`LICENSE` in this folder).
Every changed file says so in its header.

## Files here

| File | Changes |
|---|---|
| `lp0_core.{h,c}` | `lp0_ppg` (pulse estimator), `lp0_bar` and the four-light patterns removed: heart rate comes from `lib/hr`. Motion and step constants for 32 Hz (was 25). ECG beat detector for 256 Hz (was 250): high-pass 0.01953, search 61, moving average 38 samples. New RAW_RECORD command, colour stream bit; a missing device callback answers NO_SENSOR; RAW_INFO reports whether recording. |
| `lp0_health.{h,c}` | `lp0_clean` (motion filter) removed. HRV band-pass recomputed with scipy for 32 Hz. |
| `lp0_raw.{h,c}` | 16 pages per block (NOR 64 KB erase), block count set at run time (max 224), magic `SRW2`, 32/32/256 Hz with sample times in microseconds, one erase per tick. |
| `lp0_protocol.h` | Protocol 6 (was 5), edited by hand: command RAW_RECORD=16, event COLOR=43, stream bit COLOR=8, flag LOW_SIGNAL=128, RAW_INFO 16 bytes (`recording`). |

## Elsewhere

| File | From | Changes |
|---|---|---|
| `drivers/adpd4101.{h,c}` | `firmware/drivers/adpd4100.{h,c}` | SPI ADPD4100 to I2C ADPD4101; our pin and LED map; 32/256 Hz; data-ready on GPIO0, time stamp on GPIO1; colour mode; three-step low-light ladder with float LED mode; loop0's four-light code removed. |
| `lib/arm_math/arm_math.h` | `firmware/tests/host_dsp/arm_math.h` | Comment only; also used by the Zephyr build. |
| `src/main.c`, `src/ble.c`, `src/afe.c` | `firmware/app/src/` | Parts reused and rearranged; see the file headers. |
| `test/{test_adpd4101,test_front}.c`, `chip_model.h`, `test_core.c`, `test_raw.c`, `test_health.c`, `sim.h`, `band_sim.c` | `firmware/tests/` | Ported or rewritten; see the file headers. |
| `../sdk/python` | `sdk/python` | See its own NOTICE. |

`lib/nsx-physiokit/` is BSD-3-Clause (Ambiq), unmodified: `sha256sum -c SHA256SUMS`.
