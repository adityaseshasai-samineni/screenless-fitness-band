# band-fw simulation (Zephyr native_sim + laptop Bluetooth)

## Setup
- Zephyr v4.5.1 in `zephyr/` (west workspace; venv `.venv`, `west` + `requirements-base.txt` installed).
- `west config manifest.project-filter -- '-.*,+mbedtls,+tf-psa-crypto'` then `west update --narrow -o=--depth=1` (Zephyr BLE needs mbedtls + tf-psa-crypto for PSA crypto; add hal_nordic, cmsis, babblesim later).
- Toolchain: host gcc (`ZEPHYR_TOOLCHAIN_VARIANT=host`), no Zephyr SDK.

## Prerequisite (done)
`device-tree-compiler` 1.7.2 installed via apt.

## Build
    cd <your workspace>
    . .venv/bin/activate
    export ZEPHYR_TOOLCHAIN_VARIANT=host
    west build -p always -b native_sim/native/64 zephyr/samples/bluetooth/peripheral_hr -d build/peripheral_hr

Artifact: `build/peripheral_hr/zephyr/zephyr.exe` (~2 MB). Option verified via `--help`: `-bt-dev=<hciX>` (single dash; `--bt-dev=` also commonly accepted).

## Run against the laptop adapter (hci0)
While this runs, the laptop's normal Bluetooth is unavailable.
1. Release the adapter from BlueZ: `sudo systemctl stop bluetooth`
   (or `sudo btmgmt --index 0 power off`; if the app can't open hci0, also `sudo hciconfig hci0 down`).
2. `sudo ./build/peripheral_hr/zephyr/zephyr.exe -bt-dev=hci0`
3. On the phone, open nRF Connect (free) and scan: "Zephyr Heartrate Sensor" should appear.
   Connect and enable notifications on Heart Rate Measurement (0x2A37) to see simulated HR.
   Strava/other apps can also pair it as an HR sensor.
4. Ctrl+C to stop, then restore: `sudo systemctl start bluetooth`
   (or `sudo btmgmt --index 0 power on`).
