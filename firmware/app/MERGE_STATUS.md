# loop0 merge: progress
(2026-12-27)
- [x] Stage 1: drivers/, lib/loop0 (+LICENSE, NOTICE.md), lib/nsx-physiokit (SHA256SUMS verified), lib/arm_math
- [x] Stage 2: src/ band, afe, ble, store, nor, hw_stub, main; console Zephyr build ran, per-window output identical to before
- [x] Stage 3: host tests, sh test/run_all.sh: all pass (2026-12-27)
- [x] Stage 4: console, BLE, ADPD, ADPD+console builds: 0 warnings from our code; console per-window output identical to before
- [x] Stage 5: sdk/python (tested against test/band_sim.c); run_all.sh all pass
- [x] Stage 6: README.md. Merge complete; final report sent.
Audit items: 1-6 fixed and tested (gate has stated limits); 7 static estimate only (-fstack-usage on x86-64), stack 4096.
Before-merge reference: 147 windows, 89 reported, MAE 8.80 all / 6.72 reported.
