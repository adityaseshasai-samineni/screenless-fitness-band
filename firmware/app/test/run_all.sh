#!/bin/sh
# All host tests, in parallel, gcc with address and undefined-behaviour sanitizers. About half a minute on 8 cores.
# Nothing here runs on silicon or on Zephyr: see README.md for the Zephyr builds.
cd "$(dirname "$0")/.." || exit 1
B=${TMPDIR:-/tmp}/bandtest
Z=${ZEPHYR_BASE:-../zephyr} # the board tests need Bosch's BMI270 file from a Zephyr tree
mkdir -p "$B"
CF="-std=c11 -D_GNU_SOURCE -Wall -Wextra -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Wno-unused-function -DHR_NCH=2"
INC="-Ilib/loop0 -Ilib/hr -Ilib/arm_math -Ilib/nsx-physiokit/includes-api -Idrivers -Isrc"
PK=lib/nsx-physiokit/src
LIBPK="$PK/pk_ppg.c $PK/pk_hrv.c $PK/pk_imu.c $PK/pk_math.c $PK/pk_filter.c"
ENG="src/band.c lib/loop0/lp0_core.c lib/loop0/lp0_health.c lib/loop0/lp0_raw.c lib/hr/hr.c $LIBPK"
build() { # name sources...
    n=$1
    shift
    { gcc $CF $INC "$@" -lm -o "$B/$n" && "$B/$n"; } >"$B/$n.log" 2>&1
    echo $? >"$B/$n.rc"
}
build driver test/test_adpd4101.c drivers/adpd4101.c &
VB="-DADPD_PULSES=8 -DADPD_BURSTS=2 -DADPD_FLOAT_LED_WIDTH=20 -DADPD_FLOAT_TOTAL_MAX_MA=50" # version B
build driver_b test/test_adpd4101.c drivers/adpd4101.c $VB &
build front_b test/test_front.c drivers/adpd4101.c src/front.c $VB &
build front test/test_front.c drivers/adpd4101.c src/front.c &
build board test/test_board.c src/board.c drivers/bmi270.c drivers/tmp117.c drivers/npm1300.c drivers/haptic.c -I"$Z"/drivers &
build board_b test/test_board.c src/board.c drivers/bmi270.c drivers/tmp117.c drivers/npm1300.c drivers/haptic.c -I"$Z"/drivers -DHAPTIC_MAX_DUTY=50 &
build quiet test/test_quiet.c &
build guard test/test_guard.c src/guard.c &
build ble test/test_ble.c src/ble_policy.c &
build core test/test_core.c lib/loop0/lp0_core.c lib/loop0/lp0_raw.c &
build rawlog test/test_raw.c src/nor.c lib/loop0/lp0_core.c lib/loop0/lp0_raw.c &
build health test/test_health.c lib/loop0/lp0_health.c lib/loop0/lp0_core.c lib/loop0/lp0_raw.c lib/hr/hr.c $LIBPK &
build band test/test_band.c $ENG &
build recording test/test_recording.c $ENG &
{ sh test/run_tests.sh >"$B/hr.log" 2>&1; echo $? >"$B/hr.rc"; } &
{ (cd lib/nsx-physiokit && sha256sum -c SHA256SUMS --quiet) >"$B/vendor.log" 2>&1; echo $? >"$B/vendor.rc"; } &
{ # the Python SDK against our engine and protocol, over a pipe
    { gcc $CF $INC -Itest test/band_sim.c $ENG src/nor.c -lm -o "$B/band_sim" &&
        (cd ../sdk/python && BAND_SIM="$B/band_sim" PYTHONDONTWRITEBYTECODE=1 timeout 120 python3 test_sdk.py); } >"$B/sdk.log" 2>&1
    echo $? >"$B/sdk.rc"
} &
wait
fail=0
for t in hr driver driver_b front front_b board board_b quiet guard ble core rawlog health band recording vendor sdk; do
    [ -f "$B/$t.rc" ] || continue
    if [ "$(cat "$B/$t.rc")" = 0 ]; then
        echo "PASS $t"
        grep -h -E "checks|outside sanity|within|^  as |LIMIT|SKIPPED|VBUS at|raw log:|^python" "$B/$t.log" | sed 's/^/     /'
    else
        echo "FAIL $t"
        tail -20 "$B/$t.log"
        fail=1
    fi
    rm -f "$B/$t.rc"
done
exit $fail
