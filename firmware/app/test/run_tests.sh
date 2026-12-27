#!/bin/sh
# Host unit test: C (hr.c) vs Python (hr2.py) on held-out DaLiA S4 (12 min) and SPC TEST_15 (2 green ch). Plain gcc.
# *_pycausal = hr2.py with the |a| mean made causal (what a streaming device can do) -> pass criterion.
# *_py       = hr2.py unmodified (whole-recording |a| mean, non-causal) -> informational.
set -e
cd "$(dirname "$0")/.."
B=${TMPDIR:-/tmp}/hrtest; mkdir -p "$B"
gcc -std=c99 -O2 -Wall -Wextra -DHR_NCH=1 -Ilib/hr test/test_hr.c lib/hr/hr.c -lm -o "$B/t1"
gcc -std=c99 -O2 -Wall -Wextra -DHR_NCH=2 -Ilib/hr test/test_hr.c lib/hr/hr.c -lm -o "$B/t2"
echo "== vs hr2.py with causal |a| mean (pass criterion: >=95% within 1 bpm)"
"$B/t1" data/dalia_S4_in.csv data/dalia_S4_pycausal.csv 1.0
if [ -f data/spc_TEST_15_in.csv ]; then "$B/t2" data/spc_TEST_15_in.csv data/spc_TEST_15_pycausal.csv 1.0
else echo "SKIPPED spc_TEST_15: recording not in this repo (see data/README.md)"; fi
echo "== vs hr2.py unmodified (informational)"
"$B/t1" data/dalia_S4_in.csv data/dalia_S4_py.csv 1.0 || true
[ ! -f data/spc_TEST_15_in.csv ] || "$B/t2" data/spc_TEST_15_in.csv data/spc_TEST_15_py.csv 1.0 || true
