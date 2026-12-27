/* SPDX-License-Identifier: Apache-2.0
 * Parts follow loop0 firmware/tests, Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0. CHANGED for the DIY Band.
 * front.c with the real driver against the chip model: the LED supply (BOOST_EN), the dock, faults and recovery. */
#include "chip_model.h"
#include "front.h"

static adpd4101_t d;
static front_t f;
static uint32_t now; /* ms */
static bool vbus, boost;
static int unsafe_vbus, unsafe_unready, powered_ms, boosts;

static bool chip_lit(void) { /* would light flow if the LED supply were there? running, with LED current set */
    if (!(c.r[0x10] & 1))
        return false;
    for (int s = 0; s <= (c.r[0x10] >> 8 & 15); s++)
        if (c.r[0x105 + 0x20 * s] || c.r[0x106 + 0x20 * s])
            return true;
    return false;
}
static void boost_pin(bool on) {
    if (on && !boost)
        boosts++;
    if (on && vbus)
        unsafe_vbus++;
    boost = on;
}
static bool supply_ok, supply_on;
static int supply_offs;
static bool supply(bool on) {
    if (!on) {
        supply_offs += supply_on;
        supply_on = false;
        return true;
    }
    supply_on = supply_ok;
    return supply_ok;
}
static void boost_sleep(void *x, int ms) { nap(x, ms); }
static void fresh_front(double ctr) {
    world(ctr);
    memset(&d, 0, sizeof d);
    d.bus = (adpd4101_bus_t){bus_write, bus_write_read, boost_sleep, pulse, NULL};
    now = 0;
    vbus = boost = false;
    unsafe_vbus = unsafe_unready = powered_ms = boosts = 0;
    front_init(&f, &d, boost_pin);
}
/* the sensor thread, one round per 31 ms */
static int run(double seconds) {
    int samples = 0;
    float g;
    for (int i = 0; i < (int)(seconds * 32); i++) {
        front_tick(&f, now, vbus);
        if (boost && vbus)
            unsafe_vbus++;
        if (boost && !f.ready)
            unsafe_unready++;
        nap(0, 31);
        advance(0.25e-3);
        now += 31;
        powered_ms += boost ? 31 : 0;
        if (f.ready && d.mode != ADPD_STOP) {
            if (adpd4101_poll(&d))
                front_fail(&f, now);
            else if (!adpd4101_ppg(&d, &g)) {
                samples += boost; /* no supply, no light */
                if (boost)
                    front_sample(&f, now);
                if (adpd4101_agc(&d))
                    front_fail(&f, now);
            }
        }
    }
    return samples;
}

int main(void) {
    /* normal start: LEDs unpowered until the chip is set up, then on */
    fresh_front(0.03);
    CHECK(!boost, "BOOST_EN must start low");
    int n = run(5);
    CHECK(f.ready && boost && n > 140 && !front_fault(&f), "did not start: ready %d boost %d samples %d", f.ready, boost, n);

    /* on the dock: LED supply off at once, chip stopped */
    vbus = true;
    front_tick(&f, now, true);
    CHECK(!boost && !(c.r[0x10] & 1), "on the dock: boost %d opmode %04x", boost, c.r[0x10]);
    CHECK(front_ecg(&f, now, true) < 0 && front_contact(&f, now) < 0 && !boost, "ECG or contact allowed on the dock");
    front_color(&f, now, true);
    CHECK(!boost && !(c.r[0x10] & 1), "colour mode lit on the dock");
    front_color(&f, now, false);
    int before = boosts;
    c.touched[0] = c.touched[1] = false;
    CHECK(front_learn_open(&f) == 0 && !boost && boosts == before && !(c.r[0x10] & 1), "learning the open level powered the LEDs");
    CHECK(d.open_known, "open level not learned");
    run(20);
    CHECK(!boost && boosts == before && !unsafe_vbus, "BOOST_EN high with VBUS present (%d)", unsafe_vbus);
    vbus = false;
    CHECK(run(3) > 80 && boost, "did not come back off the dock");

    /* stop must succeed eventually: bus dead at the moment of docking */
    c.bus_dead = 1;
    vbus = true;
    front_tick(&f, now, true);
    CHECK(!boost, "BOOST_EN must drop although the bus is dead");
    CHECK(c.r[0x10] & 1, "model: chip still running, the stop could not arrive");
    run(3);
    CHECK(f.stop_pending && !boost, "stop given up");
    c.bus_dead = 0;
    run(0.2);
    CHECK(!(c.r[0x10] & 1) && !f.stop_pending, "stop never arrived");
    vbus = false;
    run(70);
    CHECK(f.ready && boost && !unsafe_vbus, "did not recover");

    /* a dead bus: LEDs off at once, retries after 1, 5, 30, 60, 60 s */
    fresh_front(0.03);
    run(70);
    c.bus_dead = 1;
    run(0.5);
    CHECK(!boost && front_fault(&f), "bus dead: boost %d fault %d", boost, front_fault(&f));
    int tries = 0, at[8] = {0};
    uint32_t from = now, last = f.retry_at;
    while (tries < 6 && now - from < 400000) {
        run(1.0 / 32);
        if (f.retry_at != last) {
            at[tries++] = (int)((f.retry_at - now + 500) / 1000);
            last = f.retry_at;
        }
        CHECK(!boost, "LEDs powered during a fault");
    }
    CHECK(tries == 6 && at[0] == 5 && at[1] == 30 && at[2] == 60 && at[5] == 60, "back-off %d %d %d %d %d %d", at[0], at[1], at[2], at[3], at[4], at[5]);
    uint16_t ep = d.epoch;
    c.bus_dead = 0;
    n = run(75);
    CHECK(f.ready && boost && n > 100 && d.epoch != ep && d.level == ADPD_TIA100, "no recovery: ready %d, %d samples", f.ready, n);
    run(61);
    CHECK(f.fails == 0, "the delays must start again after a healthy minute");

    /* one failed transfer anywhere (start, ladder, stop) is recovered, never with LEDs left powered on a stopped chip */
    int recovered = 0;
    for (int k = 1; k < 1500; k += 7) {
        fresh_front(0.002);
        c.fail_after = k;
        run(12);
        CHECK(f.ready && boost && chip_lit() && d.mode == ADPD_PPG && !unsafe_unready, "failure at transfer %d not recovered (ready %d boost %d)", k, f.ready, boost);
        recovered++;
    }

    /* the light stops arriving (chip hangs): LEDs off after 2 s, then re-start */
    fresh_front(0.03);
    run(5);
    c.next = 1e9; /* the chip stops sampling but still answers */
    uint32_t t = now;
    while (boost && now - t < 5000)
        run(1.0 / 32);
    CHECK(now - t <= FRONT_STUCK_MS + 100 && front_fault(&f), "stuck LEDs cut after %u ms", now - t);
    run(3);
    CHECK(f.ready && boost && (c.r[0x10] & 1), "no re-start after the cut");

    /* a switched supply (LOADSW1): waited for, not a failure; cycled after a fault; hold for the motor */
    fresh_front(0.03);
    f.supply = supply;
    supply_ok = supply_on = false;
    run(5);
    CHECK(!f.ready && !boost && !f.fails && !c.resets, "no supply yet: waiting, nothing touched (%d fails)", f.fails);
    supply_ok = true;
    run(3);
    CHECK(f.ready && boost && supply_on, "starts once the supply is there");
    CHECK(front_hold(&f, now, true) && !boost && !(c.r[0x10] & 1), "motor hold: LEDs off");
    run(2);
    CHECK(!boost && f.ready && !f.fails, "held, not failed");
    CHECK(!front_hold(&f, now, false), "released");
    run(1);
    CHECK(boost, "and lit again");
    CHECK(front_ecg(&f, now, true) == 0 && !front_hold(&f, now, true) && boost, "an ECG is not interrupted");
    front_ecg(&f, now, false);
    front_hold(&f, now, false);
    int offs = supply_offs;
    front_fail(&f, now);
    CHECK(!boost && !supply_on && supply_offs == offs + 1, "a fault power-cycles the chip");
    run(3);
    CHECK(f.ready && boost && supply_on, "and it comes back");

    printf("%d failures swept; %d checks, %d failed\n", recovered, all, bad);
    return bad != 0;
}
