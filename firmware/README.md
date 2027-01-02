# Firmware

Never run on a real chip. The tests run on a PC.

- `app/`: the firmware for both bands ([details](app/README.md))
- `boards-air/`: board files for the Air-size band
- `sdk/python/`: PC tool that talks to the band
- `README-sim.md`: Bluetooth test with a laptop

## Build
The code needs Zephyr v4.5.1 and its SDK, which are not in this repo. Put `app`, `boards-air` and `sdk` in a folder, then in that folder, with a Python environment active:

```sh
pip install west
west init -m https://github.com/zephyrproject-rtos/zephyr --mr v4.5.1 .
west config manifest.project-filter -- '-.*,+mbedtls,+tf-psa-crypto,+hal_nordic,+cmsis_6'
west update --narrow -o=--depth=1
pip install -r zephyr/scripts/requirements-base.txt

west build -p always -b band_a app -d build/arm_a -- -DBOARD_ROOT=$PWD/app
west build -p always -b band_air/nrf54l15/cpuapp app -d build/arm_b -- -DBOARD_ROOT=$PWD/boards-air
```

Tests: `sh app/test/run_all.sh`. The two `board` tests need the `zephyr` folder next to `app`, or `ZEPHYR_BASE` set to a Zephyr tree.

## Other people's work
- `app/lib/loop0`, `sdk/python` and parts of the drivers, app and tests: [loop0](https://github.com/Het-Bhavsar/loop0), © 2026 Het Bhavsar, Apache-2.0, changed by us ([list](app/lib/loop0/NOTICE.md))
- `app/lib/nsx-physiokit`: Ambiq, BSD-3-Clause, unchanged
- `app/data` and `app/src/stream_data.c`: cut from PPG-DaLiA, CC BY 4.0 ([details](app/data/README.md))
