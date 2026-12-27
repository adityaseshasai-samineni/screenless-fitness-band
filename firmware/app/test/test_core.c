/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0 (firmware/tests).
 * CHANGED for the DIY Band firmware (2026-12): lp0_ppg and light-bar tests removed; 32 Hz motion and clock steps, 256 Hz ECG; RAW_RECORD, stream bit and NULL-callback checks added. */
#include "sim.h"
#include "lp0_raw.h"
#include <stdio.h>
static int bad, all;
#define CHECK(c, ...)                                                                                        \
    do {                                                                                                     \
        all++;                                                                                               \
        if (!(c)) {                                                                                          \
            bad++;                                                                                           \
            printf("FAIL line %d: ", __LINE__);                                                              \
            printf(__VA_ARGS__);                                                                             \
            puts("");                                                                                        \
        }                                                                                                    \
    } while (0)
static uint8_t rx[4096];
static size_t rxn;
static int frames, hapt, ecg_on;
static uint32_t tset;
static void s_send(lp0_dev_t *d, const uint8_t *f, size_t n) {
    (void)d;
    frames++;
    memcpy(rx, f, n);
    rxn = n;
}
static int s_h(lp0_dev_t *d, uint8_t e) {
    (void)d;
    hapt = e;
    return 0;
}
static uint8_t lit[4];
static uint16_t lit_ms;
static int s_l(lp0_dev_t *d, const uint8_t v[4], uint16_t m) {
    (void)d;
    memcpy(lit, v, 4);
    lit_ms = m;
    return 0;
}
static int batt, skin;
static int s_b(lp0_dev_t *d) {
    (void)d;
    batt++;
    return 0;
}
static int s_c(lp0_dev_t *d) {
    (void)d;
    return skin;
}
/* run the clock in 31 ms steps, as the firmware's 32 Hz loop does. Returns how many ticks sent ECG */
static int run(lp0_dev_t *d, uint32_t ms) {
    int live = 0;
    for (uint32_t e = d->now_ms + ms; (int32_t)(e - d->now_ms) > 0;) {
        d->now_ms += (uint32_t)(e - d->now_ms) < 31 ? e - d->now_ms : 31;
        lp0_safety_tick(d->safety, d->now_ms, d->safety->charging);
        live += lp0_ecg_tick(d);
    }
    return live;
}
static int s_e(lp0_dev_t *d, bool on) {
    (void)d;
    ecg_on = on;
    return 0;
}
static void s_t(lp0_dev_t *d, uint32_t u, int16_t z) {
    (void)d;
    (void)z;
    tset = u;
}
static uint8_t cmd(lp0_dev_t *d, uint8_t c, const void *p, uint8_t n) {
    uint8_t b[300];
    size_t k = lp0_frame(b, c, 9, p, n);
    lp0_receive(d, b, k);
    return rx[3];
}
int main(void) {
    CHECK(lp0_crc16((const uint8_t *)"123456789", 9) == 0x29B1, "crc");
    float eworst = 0; /* heart trace */
    for (int bpm = 45; bpm <= 180; bpm += 15) {
        lp0_ecg_t e = {0};
        heart_t h = {0};
        int beats = 0;
        for (int i = 0; i < LP0_ECG_HZ * 30; i++) {
            heart(&h, 1.0 / LP0_ECG_HZ, bpm, 1);
            float v = ecg_wave((float)(h.t - h.beat), 60.0f / bpm) + 0.03f * gauss() +
                      0.3f * sinf(i * 0.0061f) + 0.03f * sinf(i * 2 * 3.14159f * 50 / LP0_ECG_HZ);
            beats += lp0_ecg_push(&e, v);
        }
        if (fabsf(e.hr - bpm) > eworst)
            eworst = fabsf(e.hr - bpm);
        CHECK(fabsf(e.hr - bpm) < 1.5f, "ecg %d read %.1f", bpm, e.hr);
        CHECK(abs(beats - (int)(28 * bpm / 60.0f)) <= 3, "ecg beats %d at %d", beats, bpm);
    }
    printf("ecg rate: worst error %.2f bpm over 45 to 180 bpm\n", eworst);
    {
        lp0_motion_t m = {0};
        for (int i = 0; i < 32 * 60; i++) {
            float s = sinf(2 * 3.14159f * 1.8f * i / 32.0f);
            lp0_motion_push(&m, 0.02f * gauss(), 0, 1 + 0.25f * s);
        }
        printf("steps: 108 taken, counted %u\n", m.steps);
        CHECK(abs((int)m.steps - 108) <= 5, "steps %u", m.steps);
        lp0_motion_t q = {0};
        for (int i = 0; i < 32 * 60; i++)
            lp0_motion_push(&q, 0.01f * gauss(), 0.01f * gauss(), 1);
        CHECK(q.steps == 0, "steps at rest %u", q.steps);
    }
    /* log: wrap, reboot, power cut, damage */
    memset(fl, 0xFF, FSIZE);
    lp0_log_t l;
    CHECK(!lp0_log_open(&l, &FLASH) && l.next == 0, "empty log");
    lp0_log_record_t r = {0}, g;
    uint32_t total = l.slots * 2 + 37;
    for (uint32_t i = 0; i < total; i++) {
        r.time = 1000 + i * 60;
        r.hr_x10 = (uint16_t)(600 + i % 90);
        CHECK(!lp0_log_add(&l, &r), "add");
        if (i % 977 == 0) {
            lp0_log_t q;
            lp0_log_open(&q, &FLASH);
            CHECK(q.next == l.next && q.first == l.first, "reopen at %u gives %u..%u want %u..%u", i, q.first,
                  q.next, l.first, l.next);
        }
    }
    CHECK(!lp0_log_get(&l, l.next - 1, &g) && g.time == 1000 + (total - 1) * 60, "newest");
    CHECK(!lp0_log_get(&l, l.first, &g) && g.index == l.first, "oldest");
    CHECK(lp0_log_get(&l, l.first - 1, &g), "expired must be gone");
    printf("log: %u records written into %u slots, kept %u\n", total, l.slots, l.next - l.first);
    fail_after = 7;
    lp0_log_add(&l, &r);
    fail_after = -1;
    {
        lp0_log_t q;
        lp0_log_open(&q, &FLASH);
        r.time = 77;
        CHECK(!lp0_log_add(&q, &r), "add after power cut");
        CHECK(!lp0_log_get(&q, q.next - 1, &g) && g.time == 77, "record after power cut");
        CHECK(lp0_log_get(&q, q.next - 2, &g), "half-written record must be refused");
        l = q;
    }
    /* safety */
    lp0_safety_t s = {0};
    s.ecg_on = true;
    s.ecg_until = 30000;
    CHECK(!lp0_safety_tick(&s, 1000, false), "ecg may run");
    CHECK(lp0_safety_tick(&s, 1100, true) && !s.ecg_on, "charger must stop ecg");
    CHECK(!lp0_safety_ecg_allowed(&s), "ecg blocked on charger");
    s = (lp0_safety_t){0};
    s.led_on = true;
    s.led_since = 0;
    for (uint32_t t = 0; t < 5000; t += 100) {
        s.last_frame = t;
        lp0_safety_tick(&s, t, false);
    }
    CHECK(s.led_on, "healthy leds stay on");
    for (uint32_t t = 5000; t < 7200; t += 100)
        lp0_safety_tick(&s, t, false);
    CHECK(!s.led_on && s.fault, "stuck leds must go off");
    s = (lp0_safety_t){0};
    {
        lp0_safety_t w = {0};
        w.ecg_on = true;
        w.ecg_until = 500;
        CHECK(!lp0_safety_tick(&w, 0xFFFFFF00u, false), "clock wrap keeps ecg");
        CHECK(lp0_safety_tick(&w, 600, false), "clock wrap ends ecg");
    }
    /* protocol */
    lp0_dev_t d = {
        .send = s_send, .haptic = s_h, .light = s_l, .battery = s_b, .contact = s_c, .ecg = s_e, .set_time = s_t, .log = &l, .safety = &s};
    CHECK(cmd(&d, LP0_CMD_GET_INFO, 0, 0) == 0 && rxn == 5 + 1 + LP0_INFO_SIZE, "info");
    uint8_t t6[6] = {1, 2, 3, 4, 74, 1};
    CHECK(!cmd(&d, LP0_CMD_SET_TIME, t6, 6) && tset == 0x04030201, "time");
    CHECK(cmd(&d, LP0_CMD_SET_TIME, t6, 5) == LP0_ST_BAD_ARGUMENT, "short time");
    uint8_t u = 14;
    CHECK(!cmd(&d, LP0_CMD_HAPTIC, &u, 1) && hapt == 14, "haptic");
    CHECK(cmd(&d, 99, 0, 0) == LP0_ST_UNKNOWN, "unknown");
    /* alarm: rings on time, every 2 s for a minute, stops when told, never at a wrong hour. Also across the clock wrap */
    for (uint32_t t0 = 50000;; t0 = 0xFFFFF000u) {
        uint8_t al[5] = {0, 0, 0, 0, 47};
#define AT(x) (al[0] = (uint8_t)(x), al[1] = (uint8_t)((x) >> 8), al[2] = (uint8_t)((x) >> 16), al[3] = (uint8_t)((x) >> 24), cmd(&d, LP0_CMD_ALARM, al, 5))
        const uint32_t U = 1800000000u;
        d.unix_s = U;
        d.now_ms = t0;
        CHECK(AT(U) == LP0_ST_BAD_ARGUMENT && AT(U - 5) == LP0_ST_BAD_ARGUMENT && AT(U + 9 * 86400u) == LP0_ST_BAD_ARGUMENT && !d.alarm_at, "alarm in the past or too far");
        al[4] = 0;
        CHECK(AT(U + 10) == LP0_ST_BAD_ARGUMENT, "alarm without a buzz");
        al[4] = 47;
        CHECK(!AT(U + 10), "alarm set");
        int buzz = 0, first = -1, last = -1;
        for (int i = 0; i < 25 * 90; i++) {
            d.now_ms = t0 + i * 40;
            d.unix_s = U + i / 25;
            hapt = 0;
            lp0_alarm_tick(&d);
            if (hapt == 47) {
                buzz++;
                last = i / 25;
                if (first < 0)
                    first = i / 25;
            }
        }
        CHECK(buzz == 30 && first == 10 && last == 68 && !d.alarm_on && !d.alarm_at, "alarm rings 30 times in one minute");
        d.unix_s = U;
        CHECK(!AT(U + 1), "alarm again");
        d.unix_s = U + 1;
        lp0_alarm_tick(&d);
        CHECK(d.alarm_on && rx[0] == LP0_EVT_ALARM_STATE && rx[3] == 1, "alarm reports");
        CHECK(!AT(0) && !d.alarm_on, "alarm stopped by the phone");
        d.now_ms += 5000;
        hapt = 0;
        lp0_alarm_tick(&d);
        CHECK(!hapt, "silent after the stop");
        CHECK(!AT(U + 100), "alarm before a clock jump");
        d.unix_s = U + 100 + LP0_ALARM_LATE_S + 1;
        lp0_alarm_tick(&d);
        CHECK(!hapt && !d.alarm_on && !d.alarm_at, "far too late: dropped");
        /* charging watch */
        lp0_charge_t c = {0};
        uint32_t m = 60000;
        CHECK(!lp0_charge_stuck(&c, t0, true, 40) && !lp0_charge_stuck(&c, t0 + 29 * m, true, 40) && lp0_charge_stuck(&c, t0 + 31 * m, true, 40), "no gain in 30 minutes");
        CHECK(!lp0_charge_stuck(&c, t0 + 32 * m, true, 41) && !lp0_charge_stuck(&c, t0 + 60 * m, true, 41) && lp0_charge_stuck(&c, t0 + 63 * m, true, 41), "a gain clears it");
        CHECK(!lp0_charge_stuck(&c, t0 + 64 * m, false, 41) && !lp0_charge_stuck(&c, t0 + 200 * m, false, 41) && !lp0_charge_stuck(&c, t0 + 201 * m, true, 41), "off the charger");
        CHECK(!lp0_charge_stuck(&c, t0 + 202 * m, true, 97) && !lp0_charge_stuck(&c, t0 + 300 * m, true, 97), "nearly full is no fault");
        if (t0 == 0xFFFFF000u)
            break;
    }
    u = 30;
    s.charging = true;
    CHECK(cmd(&d, LP0_CMD_ECG_START, &u, 1) == LP0_ST_REFUSED_CHARGING && !ecg_on, "ecg on charger");
    s.charging = false;
    CHECK(!cmd(&d, LP0_CMD_ECG_START, &u, 1) && ecg_on && s.ecg_on, "ecg start");
    CHECK(cmd(&d, LP0_CMD_ECG_START, &u, 1) == LP0_ST_BUSY, "second start");
    CHECK(!cmd(&d, LP0_CMD_ECG_STOP, 0, 0) && !ecg_on && !s.ecg_on && !s.ecg_phase, "ecg stop");
#define LAST (rx[0] == LP0_EVT_ECG_STATE ? rx[3] : 0)
    for (uint32_t t0 = 0;; t0 = 0xFFFFF000u) { /* again across the 49-day clock wrap */
        d.now_ms = t0;
        skin = 1;
        CHECK(cmd(&d, LP0_CMD_ECG_START, &u, 1) == LP0_ST_FRAME_ON_SKIN && !ecg_on, "frame on wrist refused");
        skin = -1;
        CHECK(cmd(&d, LP0_CMD_ECG_START, &u, 1) == LP0_ST_NO_SENSOR && !ecg_on, "no contact sensor");
        skin = 0;
        CHECK(!cmd(&d, LP0_CMD_ECG_START, &u, 1) && ecg_on, "start untouched");
        CHECK(run(&d, 4000) == 0 && s.ecg_phase == 1, "nothing sent before the finger");
        skin = 1;
        int live = run(&d, 30000);
        CHECK(abs(live - 30000 / 31) <= 1 && s.ecg_on, "live %d", live); /* 30 s of 31 ms rounds */
        CHECK(LAST == LP0_ECG_RECORDING, "recording event");
        run(&d, 80);
        CHECK(!ecg_on && !s.ecg_phase && LAST == LP0_ECG_FINISHED, "30 s after the finger, it ends");
        skin = 0;
        CHECK(!cmd(&d, LP0_CMD_ECG_START, &u, 1), "again");
        run(&d, 10400);
        CHECK(!ecg_on && LAST == LP0_ECG_NO_FINGER, "gives up without a finger");
        cmd(&d, LP0_CMD_ECG_START, &u, 1);
        run(&d, 400);
        skin = 1;
        run(&d, 2000);
        skin = 0;
        CHECK(run(&d, 400) == 13, "a short slip is forgiven"); /* 400 ms in 31 ms rounds */
        skin = 1;
        run(&d, 400);
        CHECK(ecg_on, "still recording");
        skin = 0;
        run(&d, 600);
        CHECK(!ecg_on && LAST == LP0_ECG_FINGER_LIFTED, "a real lift ends it");
        cmd(&d, LP0_CMD_ECG_START, &u, 1);
        skin = 1;
        run(&d, 1000);
        s.charging = true;
        run(&d, 40);
        CHECK(!ecg_on && LAST == LP0_ECG_CHARGER, "charger ends it");
        s.charging = false;
        if (t0)
            break;
    }
    skin = 0;
    /* lights */
    uint8_t li[6] = {1, 2, 3, 4, 0xF4, 1};
    CHECK(!cmd(&d, LP0_CMD_LIGHT, li, 6) && !memcmp(lit, li, 4) && lit_ms == 500, "light");
    CHECK(cmd(&d, LP0_CMD_LIGHT, li, 5) == LP0_ST_BAD_ARGUMENT, "old light format");
    CHECK(!cmd(&d, LP0_CMD_SHOW_BATTERY, 0, 0) && batt == 1, "show battery");
    { /* the band has no lights and may have no motor: absent callbacks answer NO_SENSOR */
        lp0_dev_t bare = {.send = s_send, .log = &l, .safety = &s};
        uint8_t q = 30;
        CHECK(cmd(&bare, LP0_CMD_LIGHT, li, 6) == LP0_ST_NO_SENSOR && cmd(&bare, LP0_CMD_SHOW_BATTERY, 0, 0) == LP0_ST_NO_SENSOR &&
                  cmd(&bare, LP0_CMD_HAPTIC, &q, 1) == LP0_ST_NO_SENSOR && cmd(&bare, LP0_CMD_SET_TIME, t6, 6) == LP0_ST_NO_SENSOR &&
                  cmd(&bare, LP0_CMD_ECG_START, &q, 1) == LP0_ST_NO_SENSOR, "bare device");
        uint8_t mask = LP0_STREAM_COLOR, on = 1;
        CHECK(!cmd(&bare, LP0_CMD_STREAM, &mask, 1) && bare.stream == 8, "colour stream bit");
        mask = 16;
        CHECK(cmd(&bare, LP0_CMD_STREAM, &mask, 1) == LP0_ST_BAD_ARGUMENT, "unknown stream bit");
        CHECK(cmd(&bare, LP0_CMD_RAW_RECORD, &on, 1) == LP0_ST_NO_SENSOR && !bare.raw_on, "no raw log, no recording");
        static lp0_raw_t raw;
        raw.state = LP0_RAW_READY;
        bare.raw = &raw;
        CHECK(!bare.raw_on && !cmd(&bare, LP0_CMD_RAW_RECORD, &on, 1) && bare.raw_on, "record on");
        CHECK(!cmd(&bare, LP0_CMD_RAW_INFO, 0, 0) && rxn == 5 + 1 + LP0_RAW_INFO_SIZE && rx[4 + 15] == 1, "info says recording");
        on = 2;
        CHECK(cmd(&bare, LP0_CMD_RAW_RECORD, &on, 1) == LP0_ST_BAD_ARGUMENT, "bad value");
        on = 0;
        CHECK(!cmd(&bare, LP0_CMD_RAW_RECORD, &on, 1) && !bare.raw_on, "record off");
    }
    u = 61;
    CHECK(cmd(&d, LP0_CMD_ECG_START, &u, 1) == LP0_ST_BAD_ARGUMENT, "ecg too long");
    uint8_t er[4] = {1, 2, 3, 4};
    CHECK(cmd(&d, LP0_CMD_LOG_ERASE, er, 4) == LP0_ST_BAD_ARGUMENT && d.log->next, "erase needs its key");
    uint8_t rd[8] = {0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF};
    frames = 0;
    CHECK(!cmd(&d, LP0_CMD_LOG_READ, rd, 8), "log read");
    while (lp0_log_pump(&d, 8)) {
    }
    CHECK(rx[0] == LP0_EVT_LOG_END, "log end");
    printf("log sync: %d frames for %u slots\n", frames, l.next - l.first);
    /* erasing 2,048 sectors at once would take 92 s; the watchdog bites after 4 */
    uint8_t key[4] = {0x53, 0x41, 0x52, 0x45};
    uint32_t end = l.next;
    erases = 0;
    CHECK(!cmd(&d, LP0_CMD_LOG_ERASE, key, 4) && erases == 1, "erase command: %d sectors in one go", erases);
    CHECK(l.first == l.next && l.next >= end, "empty at once, numbers go on");
    uint32_t from = l.next;
    for (int i = 0; l.wipe && i < 1000; i++) {
        int was = erases;
        lp0_log_tick(&l);
        CHECK(erases - was <= 1, "one sector per tick");
        if (i % 3 == 0) {
            lp0_log_record_t r = {.time = 5000 + i};
            CHECK(!lp0_log_add(&l, &r), "add while erasing");
        }
    }
    CHECK(!l.wipe, "erase finishes");
    for (uint32_t i = from; i < l.next; i++) {
        lp0_log_record_t r;
        CHECK(!lp0_log_get(&l, i, &r) && r.time >= 5000, "record %u added while erasing", i);
    }
    for (int s = 0; s < FSIZE; s += 4096) {
        lp0_log_record_t r;
        bool blank = fl[s] == 0xFF && fl[s + 1] == 0xFF && fl[s + 2] == 0xFF && fl[s + 3] == 0xFF;
        uint32_t i = fl[s] | fl[s + 1] << 8 | fl[s + 2] << 16 | (uint32_t)fl[s + 3] << 24;
        CHECK(blank || (i >= from && !lp0_log_get(&l, i, &r)), "old data left in sector %d", s / 4096);
    }
    lp0_log_t again;
    lp0_log_open(&again, &FLASH);
    CHECK(again.next == l.next, "found again after a restart");
    for (int i = 0; i < 400000; i++) {
        uint8_t b[64];
        int n = (int)((rnd() + 1) * 31.9f);
        for (int k = 0; k < n; k++)
            b[k] = (uint8_t)((rnd() + 1) * 127.9f);
        if (n > 5 && i % 2) {
            b[2] = (uint8_t)(n - 5);
            b[0] %= 17;
            if (b[0] == LP0_CMD_LOG_ERASE)
                b[0] = 0;
            uint16_t c = lp0_crc16(b, n - 2);
            b[n - 2] = (uint8_t)c;
            b[n - 1] = (uint8_t)(c >> 8);
        }
        lp0_receive(&d, b, n);
        lp0_log_pump(&d, 2);
        lp0_ecg_tick(&d);
    }
    CHECK(d.log->next >= d.log->first, "state after 400,000 random frames");
    printf("random input: 400,000 frames, no crash\n");
    printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
