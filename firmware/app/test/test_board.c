/* SPDX-License-Identifier: Apache-2.0
 * The BMI270, TMP117 and nPM1300 drivers, the board logic with its BOOST_EN gate, and the motor arbiter, against the
 * chip models in chips.h. */
#include "chips.h"
#include "board.h"
#include "sensor/bosch/bmi270/bmi270_config_file.h" /* Bosch's blob, from the Zephyr tree */

#define CFG bmi270_config_file_max_fifo

static board_t b;
static uint32_t now; /* ms */
static bool boost, motor_on;
static int motor_duty;
#define DUTY(x) ((x) < HAPTIC_MAX_DUTY ? (x) : HAPTIC_MAX_DUTY)
#define START(d) ((d) * HAPTIC_RAMP_START_PCT / 100)
static int unsafe;      /* BOOST_EN raised, or seen high at a check, while VBUS was there and announced */
static int rises;

static unsigned lk(void *c) { (void)c; return 0; }
static void unlk(void *c, unsigned k) { (void)c, (void)k; }
static uint64_t plug_us, worst_us; /* when VBUS appeared; the longest BOOST_EN stayed high after that */
static int lit_after_irq;
static bool line_broken;
static void boost_pin(void *c, bool on)
{
    (void)c;
    if (!on && boost && pm.vbus && plug_us && us_now - plug_us > worst_us)
        worst_us = us_now - plug_us;
    if (on && !boost)
        rises++;
    /* raising it with VBUS present is allowed only in the window in which the chip has not yet told anyone */
    if (on && !boost && pm.vbus && npm_irq_line())
        unsafe++;
    if (on && !pm.sw1)
        unsafe++; /* LED supply without the front end's supply */
    boost = on;
}
static bool irq_line(void *c) { (void)c; return !line_broken && npm_irq_line(); }
static void motor(void *c, int duty)
{
    (void)c;
    motor_duty = duty;
    motor_on = duty > 0;
}

static void fresh(void)
{
    bm.good_cfg = CFG;
    bm.good_len = sizeof CFG;
    chips_power_up();
    memset(&b, 0, sizeof b);
    b.io = (board_io_t){lk, unlk, boost_pin, irq_line, NULL, motor, NULL};
    b.pmic.bus = NPM_BUS;
    b.pmic.chg = (npm1300_charge_t)NPM1300_BAND_CHARGE;
    b.imu = (bmi270_t){.bus = BMI_BUS, .cfg = CFG, .cfg_len = sizeof CFG, .axis = {2, 1, -3}};
    b.temp.bus = TMP_BUS;
    now = 1000;
    us_now = 1000000;
    boost = motor_on = false;
    unsafe = rises = 0;
    board_init(&b, now);
}
/* the edge interrupt: delivered when the line rises */
static bool deliver = true, line_was;
static void edge(void)
{
    bool l = npm_irq_line();
    if (l && !line_was && deliver)
        board_irq(&b);
    line_was = l;
}
static void step(int ms) /* the board thread */
{
    for (int i = 0; i < ms; i += 31) {
        now += 31;
        us_now += 31000;
        edge();
        board_tick(&b, now);
        edge();
    }
}

static void test_bmi(void)
{
    fresh();
    bmi270_t d = b.imu;
    CHECK(bmi270_init(&d) == 0, "init");
    CHECK(!bm.violations, "%d datasheet rules broken", bm.violations);
    CHECK(bm.r[0x40] == 0x08 && bm.r[0x41] == 0x02 && bm.r[0x49] == 0x40 && bm.r[0x7D] == 0x04 && bm.r[0x7C] == 0x03,
          "setup: %02x %02x %02x %02x %02x", bm.r[0x40], bm.r[0x41], bm.r[0x49], bm.r[0x7D], bm.r[0x7C]);
    bm.g[0] = 0.5f, bm.g[1] = -0.25f, bm.g[2] = -0.83f;
    float sum[3] = {0};
    bmi270_read(&d, sum);
    int n = 0;
    memset(sum, 0, sizeof sum);
    for (int i = 0; i < 32; i++) {
        us_now += 31250;
        int k = bmi270_read(&d, sum);
        CHECK(k >= 2 && k <= 4, "%d frames in 31.25 ms", k);
        n += k;
    }
    CHECK(n >= 98 && n <= 104, "%d frames in 1 s", n);
    /* output x = chip y, y = chip x, z = -chip z */
    CHECK(fabsf(sum[0] / n + .25f) < .002f && fabsf(sum[1] / n - .5f) < .002f && fabsf(sum[2] / n - .83f) < .002f,
          "axes %f %f %f", sum[0] / n, sum[1] / n, sum[2] / n);
    us_now += 2000000; /* nobody read for 2 s */
    CHECK(bmi270_read(&d, sum) == 0 && bm.fifo_n == 0, "a stale FIFO is thrown away");
    CHECK(!bm.violations && !bm.overread, "rules %d, over-reads %d", bm.violations, bm.overread);

    fresh();
    bm.id = 0x42;
    d = b.imu;
    CHECK(bmi270_init(&d) == DRV_WRONG_CHIP, "wrong chip id");
    CHECK(!(bm.r[0x7D] & 4), "a wrong chip is not written to");
    fresh();
    d = b.imu;
    uint8_t broken[sizeof CFG];
    memcpy(broken, CFG, sizeof CFG);
    broken[7] ^= 1;
    d.cfg = broken;
    CHECK(bmi270_init(&d) == DRV_TIMEOUT, "a configuration the chip rejects");
    /* every single transfer failing once: an error or success, never a hang; then a clean start works */
    fresh();
    d = b.imu;
    long t0 = transfers;
    bmi270_init(&d);
    int total = (int)(transfers - t0);
    for (int k = 1; k <= total; k++) {
        fresh();
        d = b.imu;
        bm.f.fail_at = k;
        int e = bmi270_init(&d);
        CHECK(k == 1 || e, "transfer %d failed unnoticed", k); /* the first read is retried */
        CHECK(bmi270_init(&d) == 0, "no recovery after transfer %d", k);
    }
    printf("BMI270: init is %d transfers, each failed once\n", total);
}

static void test_tmp(void)
{
    fresh();
    tmp117_t d = {.bus = TMP_BUS};
    int16_t c = 77;
    CHECK(tmp117_init(&d, 0) == 0, "init");
    CHECK((tm.cfg >> 10 & 3) == 1, "shutdown between conversions");
    CHECK(!tmp117_get(&d, 0, &c), "no value before a conversion");
    uint32_t t = 0;
#define TICK(n)                                 \
    for (int i_ = 0; i_ < (n); i_++) {          \
        t += 31;                                \
        us_now += 31000;                        \
        e = tmp117_tick(&d, t);                 \
        if (e)                                  \
            break;                              \
    }
    int e;
    TICK(8);
    CHECK(!e && tmp117_get(&d, t, &c) && c == 3320, "33.20 C read as %d (e %d)", c, e);
    CHECK((tm.cfg >> 5 & 3) == 1, "8 averages");
    TICK(1000);
    CHECK(tm.conversions >= 4 && tm.conversions <= 5, "%d conversions in 31 s", tm.conversions);
    static const struct { double w; int c; } V[] = {{-40, -4000}, {-0.005, 0}, {0.01, 1}, {42.42, 4242}, {125, 12500}};
    for (int k = 0; k < 5; k++) {
        tm.world_c = V[k].w;
        TICK(330);
        CHECK(tmp117_get(&d, t, &c) && abs(c - V[k].c) <= 1, "%f read as %d", V[k].w, c);
    }
    tm.f.dead = true;
    TICK(330);
    CHECK(e == DRV_BUS && !tmp117_get(&d, t, &c), "no stale value after a bus error");
    tm.f.dead = false;
    tm.never_ready = true;
    CHECK(tmp117_init(&d, t) == 0, "re-init");
    TICK(40);
    CHECK(e == DRV_TIMEOUT && !tmp117_get(&d, t, &c), "data ready never comes: %d", e);
    CHECK(!tm.violations, "%d datasheet rules broken", tm.violations);
    fresh();
    tm.id = 0x0116;
    CHECK(tmp117_init(&d, 0) == DRV_WRONG_CHIP, "wrong chip id");
    fresh();
    tm.id = 0x1117; /* a later revision */
    CHECK(tmp117_init(&d, 0) == 0, "revision bits are ignored");
    for (int k = 1; k <= 3; k++) {
        fresh();
        tm.f.fail_at = k;
        CHECK(tmp117_init(&d, 0) == DRV_BUS, "transfer %d", k);
    }
#undef TICK
}

static void test_npm(void)
{
    fresh();
    npm1300_t d = b.pmic;
    CHECK(npm1300_irq_setup(&d) == 0 && npm1300_configure(&d) == 0, "setup");
    CHECK(!pm.violations, "%d datasheet rules broken", pm.violations);
    /* values worked out from the datasheet tables, not by the driver */
    CHECK(pm.r[3][0x08] == 31 && pm.r[3][0x09] == 0, "124 mA: %d %d", pm.r[3][0x08], pm.r[3][0x09]);
    CHECK(pm.r[3][0x0C] == 8 && pm.r[3][0x0D] == 6, "4.20 V, warm 4.10 V: %d %d", pm.r[3][0x0C], pm.r[3][0x0D]);
    static const int NTC[4] = {749, 658, 337, 337}; /* p.30 table: 0, 10, 45, 45 C */
    for (int k = 0; k < 4; k++) {
        int code = pm.r[3][0x10 + 2 * k] * 4 + pm.r[3][0x11 + 2 * k];
        CHECK(code == NTC[k], "NTC threshold %d: %d", k, code);
    }
    CHECK(pm.r[3][0x18] * 4 + pm.r[3][0x19] == 384, "die stop 90 C");
    CHECK(pm.r[2][0x01] == 5 && pm.r[3][0x0E] == 0 && pm.r[3][0x0F] == 0 && pm.charging, "500 mA, charger on");
    CHECK(pm.r[6][0x01] == 5 && pm.r[0][0x18] == 3 && pm.r[8][0x07] == 0xC0, "interrupt pin, events, discharge");
    CHECK(npm1300_check(&d) == 0, "settings read back");
    pm.r[3][0x0C] = 15;
    CHECK(npm1300_check(&d) == DRV_NOT_SET, "a changed setting is noticed");

    fresh();
    pm.forget = true;
    d = b.pmic;
    CHECK(npm1300_configure(&d) == DRV_NOT_SET, "not an nPM1300 (nothing sticks)");
    CHECK(!pm.charging, "and the charger is left off");
    /* a failure at any transfer leaves the charger off, or the failure is after everything was set */
    fresh();
    d = b.pmic;
    long t0 = transfers;
    npm1300_configure(&d);
    int total = (int)(transfers - t0);
    for (int k = 1; k <= total; k++) {
        fresh();
        d = b.pmic;
        pm.f.fail_at = k;
        CHECK(npm1300_configure(&d) == DRV_BUS, "transfer %d of %d", k, total);
        CHECK(!pm.charging || pm.r[3][0x0C] == 8, "charging with unchecked settings after %d", k);
        CHECK(npm1300_configure(&d) == 0 && !pm.violations, "recovery after %d (%d)", k, pm.violations);
    }
    printf("nPM1300: configuration is %d transfers, each failed once\n", total);

    npm1300_batt_t m;
    pm.vbat = 3.82, pm.ntc_c = 40, pm.ibat_frac = 0.02;
    CHECK(npm1300_measure_start(&d) == 0, "start");
    us_now += 2000;
    CHECK(npm1300_measure_read(&d, &m) == 0, "read");
    CHECK(abs(m.vbat_mv - 3820) <= 5 && abs(m.batt_c10 - 400) <= 3 && m.ibat_ok && abs(m.ibat_ma + 17) <= 2,
          "%d mV, %d /10 C, %d mA", m.vbat_mv, m.batt_c10, m.ibat_ma);
    int last = 0;
    for (int mv = 3000; mv <= 4400; mv += 10) {
        int p = npm1300_percent((uint16_t)mv, 0);
        CHECK(p >= last && p <= 100, "percent at %d mV: %d", mv, p);
        last = p;
    }
}

/* ------------------------------------------------------------------ the board */
static void start_leds(void)
{
    board_afe_supply(&b, now, true);
    for (int i = 0; i < 10 && !board_afe_supply(&b, now, true); i++)
        step(31);
    board_boost(&b, now, true);
}
static void test_board(void)
{
    deliver = true;
    line_was = false;
    fresh();
    board_gate(&b, now);
    board_boost(&b, now, true);
    CHECK(!boost && board_leds_blocked(&b, now), "nothing is known yet: LEDs off");
    board_boost(&b, now, false);
    step(500);
    CHECK(!board_faults(&b), "faults %x", board_faults(&b));
    CHECK(!board_leds_blocked(&b, now) && pm.sw2 && !pm.sw1, "off the dock; flash powered, front end not");
    board_boost(&b, now, true);
    CHECK(!boost, "no boost without the front end's supply");
    start_leds();
    step(100);
    CHECK(boost && pm.sw1, "LEDs on");
    float g[3];
    CHECK(board_imu(&b, g) && fabsf(g[2] - 1) < .01f && !board_imu(&b, g), "flat on the wrist: z = +1 g, once");
    int16_t c;
    step(500);
    CHECK(board_temp(&b, now, &c) && c == 3320, "temperature");
    CHECK(board_percent(&b) == npm1300_percent(3900, -8), "percent %d", board_percent(&b));

    npm_plug(true);
    edge(); /* the interrupt alone, before the board thread runs */
    CHECK(!boost, "the interrupt drops BOOST_EN by itself");
    board_boost(&b, now, true);
    board_gate(&b, now);
    CHECK(!boost, "and it stays down");
    step(2000);
    CHECK(!boost && board_vbus_present(&b) && board_leds_blocked(&b, now) && pm.r[2][0x01] == 5, "on the dock");
    step(20000);
    CHECK(!boost && board_percent(&b) <= 99, "still");
    CHECK(!board_temp(&b, now, &c), "no skin temperature while charging");
    npm_plug(false);
    step(200);
    CHECK(boost && !board_vbus_present(&b), "back off the dock: LEDs may run again");
    npm_plug(true);
    step(100);
    CHECK(pm.r[2][0x01] == 5, "the input limit is set again after re-plugging");
    npm_plug(false);
    step(100);

    CHECK(!board_temp(&b, now, &c), "nor just after it: the case is warm");
    step(BOARD_TEMP_SETTLE_MS - 1000);
    CHECK(!board_temp(&b, now, &c), "still settling");
    step(2000);
    CHECK(board_temp(&b, now, &c) && c == 3320, "temperature again");

    /* a lost interrupt: the line stays high and the next look at it closes the gate */
    deliver = false;
    npm_plug(true);
    board_gate(&b, now);
    CHECK(!boost, "line high: off without the interrupt");
    step(100);
    deliver = true;
    npm_plug(false);
    step(200);
    CHECK(boost, "on again");

    /* PMIC stops answering: LEDs off within the freshness time */
    pm.f.dead = true;
    step(BOARD_VBUS_FRESH_MS + 31);
    CHECK(!boost && board_leds_blocked(&b, now) && (board_faults(&b) & BOARD_F_PMIC), "unknown = off");
    step(10000);
    CHECK(!boost, "stays off");
    pm.f.dead = false;
    step(70000);
    CHECK(boost && !(board_faults(&b) & BOARD_F_PMIC), "and recovers: %x", board_faults(&b));
    /* if the board thread itself stops, the timer's board_gate() closes on stale knowledge */
    now += BOARD_VBUS_FRESH_MS + 1;
    board_gate(&b, now);
    CHECK(!boost, "stale");
    step(62);

    /* the second VBUS sense (nRF52840) */
    static bool usb;
    b.io.extra_vbus = NULL;
    (void)usb;
    b.batt.error = 0;
    board_boost(&b, now, false);
    board_afe_supply(&b, now, false);
    step(100);
    CHECK(!boost && !pm.sw1, "front end unpowered");
    pm.stuck_sw1 = true;
    board_afe_supply(&b, now, true);
    board_boost(&b, now, true);
    step(200);
    CHECK(!boost && (board_faults(&b) & BOARD_F_SUPPLY), "a switch that does not close: no boost, flagged");

    CHECK(!pm.violations && !bm.violations && !tm.violations && !unsafe, "rules %d %d %d, unsafe %d", pm.violations,
          bm.violations, tm.violations, unsafe);
}

/* ------------------------------------------------------------------ VBUS plugged in at every step of an LED start */
static long plug_at;
static bool plug_after;
static void plug(void)
{
    if (!pm.vbus)
        plug_us = us_now;
    npm_plug(true);
    edge(); /* the ISR preempts the thread here */
}
static void plug_hook(long n)
{
    if ((plug_after ? -n : n) == plug_at)
        plug();
}
/* mode 0: interrupt; 1: the edge is lost (line level still read); 2: no line at all (register polling only) */
static void led_start(int plug_tick, long at_transfer, int mode)
{
    deliver = mode == 0;
    line_broken = mode == 2;
    line_was = false;
    plug_us = 0;
    fresh();
    step(500);
    b.check_at = now + 62; /* a read-back pass falls inside the start */
    plug_at = at_transfer ? transfers + at_transfer : 0;
    on_transfer = plug_hook;
    board_afe_supply(&b, now, true);
    for (int tick = 0; tick < 40; tick++) {
        if (tick == plug_tick)
            plug();
        if (board_afe_supply(&b, now, true))
            board_boost(&b, now, true);
        if (pm.vbus && deliver && boost)
            lit_after_irq++;
        step(31);
        if (pm.vbus && deliver && boost)
            lit_after_irq++;
    }
    on_transfer = NULL;
    step(62);
    CHECK(!pm.vbus || (!boost && board_vbus_present(&b)), "plug at %ld/%d: boost %d at the end", at_transfer, plug_tick,
          boost);
}
static void test_every_step(void)
{
    led_start(-1, 0, 0);
    CHECK(boost, "the start itself works");
    static const char *HOW[] = {"interrupt", "edge lost, line read", "register poll only"};
    for (int mode = 0; mode < 3; mode++) {
        int points = 0;
        worst_us = 0;
        lit_after_irq = 0;
        for (int after = 0; after < 2; after++)
            for (long k = 1; k <= 200; k++) {
                plug_after = after;
                led_start(-1, k, mode);
                points += pm.vbus;
            }
        plug_after = false;
        for (int t = 0; t < 40; t++)
            led_start(t, 0, mode);
        CHECK(!lit_after_irq, "BOOST_EN high after the interrupt: %d", lit_after_irq);
        CHECK(!unsafe, "raised with VBUS announced: %d", unsafe);
        CHECK(worst_us <= (mode == 2 ? 40000u : mode ? 8000u : 0u), "%s: BOOST_EN high %llu us after the plug", HOW[mode],
              (unsigned long long)worst_us);
        CHECK(points > 100, "%d bus positions", points);
        printf("VBUS at every step of an LED start (%d bus positions + 40 ticks), %s: BOOST_EN high at most %llu us\n",
               points, HOW[mode], (unsigned long long)worst_us);
    }
    deliver = true;
    line_broken = false;
    plug_us = 0;
}

/* ------------------------------------------------------------------ parts missing */
static void test_missing(void)
{
    for (int who = 0; who < 8; who++) {
        deliver = true;
        line_was = false;
        fresh();
        bm.f.dead = who & 1;
        tm.f.dead = who & 2;
        pm.f.dead = who & 4;
        step(5000);
        unsigned want = (who & 1 ? BOARD_F_IMU : 0) | (who & 2 ? BOARD_F_TEMP : 0) | (who & 4 ? BOARD_F_PMIC : 0);
        CHECK(board_faults(&b) == want, "faults %x, want %x", board_faults(&b), want);
        float g[3];
        int16_t c;
        CHECK(board_imu(&b, g) == !(who & 1) && board_temp(&b, now, &c) == !(who & 2), "the others keep working %d", who);
        if (who & 4) {
            board_afe_supply(&b, now, true);
            board_boost(&b, now, true);
            step(200);
            CHECK(!boost, "no PMIC, no LEDs");
        }
        bm.f.dead = tm.f.dead = pm.f.dead = false;
        step(125000);
        CHECK(!board_faults(&b) && board_imu(&b, g) && board_temp(&b, now, &c), "all back %d: %x", who, board_faults(&b));
    }
    fresh();
    step(1000);
    bm.mute = true;
    step(BOARD_IMU_SILENT_MS + 100);
    CHECK(board_faults(&b) & BOARD_F_IMU, "a silent accelerometer is noticed");
    bm.mute = false;
    step(5000);
    CHECK(!board_faults(&b), "and set up again");
    fresh();
    step(1000);
    npm_reset(); /* a brown-out forgets every setting */
    step(BOARD_CHECK_MS + 2000);
    CHECK(pm.r[3][0x08] == 31 && pm.charging && pm.sw2, "the PMIC is set up again");
}

static void test_haptic(void)
{
    deliver = true;
    line_was = false;
    fresh();
    step(500);
    CHECK(haptic_request(&b.haptic, now, 0) == 0 && !motor_on, "accepted, motor waits for the optics");
    step(62);
    CHECK(!motor_on && haptic_wants_quiet(&b.haptic), "still waiting");
    CHECK(haptic_request(&b.haptic, now, 0) != 0, "busy");
    haptic_quiet_ack(&b.haptic);
    step(31);
    CHECK(motor_on && motor_duty == START(DUTY(92)), "soft start, duty %d", motor_duty);
    step(31);
    CHECK(motor_duty > START(DUTY(92)) && motor_duty < DUTY(92), "ramping, duty %d", motor_duty);
    step(31);
    CHECK(motor_duty == DUTY(92), "on, duty %d for 3.9 V", motor_duty);
    CHECK(!haptic_erase_begin(&b.haptic), "no erase while it runs");
    step(155);
    CHECK(!motor_on && haptic_wants_quiet(&b.haptic), "200 ms, then settle");
    step(155);
    CHECK(!haptic_wants_quiet(&b.haptic), "idle");
    CHECK(haptic_erase_begin(&b.haptic), "erase");
    haptic_request(&b.haptic, now, 3);
    haptic_quiet_ack(&b.haptic);
    step(310);
    CHECK(!motor_on, "no motor during an erase");
    haptic_erase_end(&b.haptic);
    step(31);
    CHECK(motor_on, "after it");
    int on_ms = 0;
    for (int i = 0; i < 40 && motor_on; i++) {
        step(31);
        on_ms += 31;
    }
    CHECK(on_ms <= HAPTIC_MAX_MS + 31, "capped: %d ms", on_ms);
    step(500);
    haptic_request(&b.haptic, now, 3);
    haptic_quiet_ack(&b.haptic);
    step(62);
    CHECK(motor_on, "on");
    pm.f.dead = true;
    step(62);
    CHECK(!motor_on, "off on fault");
    pm.f.dead = false;
    step(5000);
    haptic_request(&b.haptic, now, 0);
    step(HAPTIC_WAIT_MS + 62);
    CHECK(!motor_on && !haptic_wants_quiet(&b.haptic), "no answer from the optics: dropped");
    npm_plug(true);
    step(100);
    haptic_request(&b.haptic, now, 0);
    haptic_quiet_ack(&b.haptic);
    step(93);
    CHECK(motor_duty == DUTY(72), "5 V on the dock: duty %d", motor_duty);
    step(500);
    npm_plug(false);
}

/* one buzz at a given cell voltage: the duty it reaches, 0 = no buzz */
static int buzz_at(double vbat)
{
    pm.vbat = vbat;
    step(BOARD_BATT_MS + 200); /* a new measurement */
    haptic_request(&b.haptic, now, 0);
    haptic_quiet_ack(&b.haptic);
    step(93);
    int d = motor_duty;
    step(600);
    return d;
}

static void test_haptic_battery(void)
{
    deliver = true;
    line_was = false;
    fresh();
    step(500);
    CHECK(HAPTIC_MAX_DUTY <= 60, "default cap");
    int full = DUTY(100 * HAPTIC_MOTOR_MV / 3800), low = DUTY(HAPTIC_LOW_DUTY), d;
    d = buzz_at(3.8);
    CHECK(d == full, "good cell: %d", d);
    d = buzz_at((HAPTIC_LOW_MV - 30) / 1000.0);
    CHECK(d == low, "low cell: %d", d);
    d = buzz_at((HAPTIC_LOCKOUT_MV - 30) / 1000.0);
    CHECK(d == 0 && !haptic_wants_quiet(&b.haptic), "too low: no buzz, %d", d);
    d = buzz_at(3.8);
    CHECK(d == full, "and again once charged: %d", d);
}

static void test_ship(void)
{
    deliver = true;
    line_was = false;
    fresh();
    step(500);
    start_leds();
    npm_plug(true);
    step(100);
    CHECK(board_shutdown(&b) != 0 && !pm.shipped && !boost, "not on the dock");
    npm_plug(false);
    step(100);
    pm.led[2] = true;
    CHECK(board_shutdown(&b) == 0, "ship");
    CHECK(pm.shipped && !pm.sw1 && !pm.sw2 && !boost && !motor_on && !pm.led[2] && !pm.violations, "everything off");
}

int main(void)
{
    test_bmi();
    test_tmp();
    test_npm();
    test_board();
    test_every_step();
    test_missing();
    test_haptic();
    test_haptic_battery();
    test_ship();
    printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
