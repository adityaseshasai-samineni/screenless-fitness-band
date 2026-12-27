/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0 (firmware/tests/band_sim.c).
 * CHANGED for the DIY Band (2026-12): runs our engine (src/band.c), 32 / 256 Hz, NOR raw log.
 *
 * Desktop stand-in for the band, for the SDK test: the real engine, protocol and logs with made-up signals.
 * Frames go over stdin/stdout, each with a 2-byte little-endian length in front. `speed` times real time.
 * It is not main.c: no threads, no Zephyr, no Bluetooth. */
#include "sim.h"
#include "band.h"
#include "nor.h"
#include <poll.h>
#include <stdio.h>
#include <unistd.h>
static void put(lp0_dev_t *d, const uint8_t *f, size_t n) {
    (void)d;
    uint8_t h[2] = {(uint8_t)n, (uint8_t)(n >> 8)};
    if (write(1, h, 2) != 2 || write(1, f, n) != (ssize_t)n)
        exit(0);
}
static int ok1(lp0_dev_t *d, uint8_t e) {
    (void)d, (void)e;
    return 0;
}
static bool skin; /* the frame already touches the wrist */
static uint32_t ecg_t0;
static bool ecg_run;
static int touch(lp0_dev_t *d) { return skin || (ecg_run && d->now_ms - ecg_t0 > 1000); }
static int ecg(lp0_dev_t *d, bool on) {
    ecg_run = on;
    ecg_t0 = d->now_ms;
    return 0;
}
static uint32_t base = 1766361600, now_s;
static void tset(lp0_dev_t *d, uint32_t u, int16_t z) {
    (void)z;
    base = u - now_s;
    if (d->raw)
        d->raw->epoch = base;
}
static uint8_t nchip[64 * NOR_BLOCK];
static int n_read(uint32_t a, void *b, size_t n) {
    memcpy(b, nchip + a, n);
    return 0;
}
static int n_write(uint32_t a, const void *b, size_t n) {
    for (size_t i = 0; i < n; i++)
        nchip[a + i] &= ((const uint8_t *)b)[i];
    return 0;
}
static int n_erase(uint32_t a, size_t n) {
    memset(nchip + a, 0xFF, n);
    return 0;
}
static nor_t nor = {n_read, n_write, n_erase, sizeof nchip};

int main(int c, char **v) {
    int speed = c > 1 ? atoi(v[1]) : 1;
    bool charging = c > 2 && atoi(v[2]);
    skin = c > 3 && atoi(v[3]);
    memset(fl, 0xFF, FSIZE);
    lp0_log_t l;
    lp0_log_open(&l, &FLASH);
    for (int i = 0; i < 1440; i++) {
        float a = sinf(i * 6.2832f / 1440);
        lp0_log_record_t r = {.time = base - (1440 - i) * 60,
                              .hr_x10 = (uint16_t)(640 - 120 * a + 25 * gauss()),
                              .rmssd_ms = (uint16_t)(48 + 18 * a + 5 * gauss()),
                              .temp_c100 = (int16_t)(3340 + 60 * a),
                              .steps = (uint16_t)(a < 0 ? 20 : 0),
                              .confidence = 90,
                              /* one night: 462 minutes asleep, up once for 12 minutes */
                              .flags = LP0_FLAG_WORN | LP0_FLAG_SIMULATED |
                                       (i >= 125 && i < 599 && !(i >= 300 && i < 312) ? LP0_FLAG_ASLEEP : 0)};
        lp0_log_add(&l, &r);
    }
    lp0_safety_t s = {.charging = charging};
    static lp0_raw_t raw;
    static lp0_nand_t nand;
    memset(nchip, 0xFF, sizeof nchip);
    nor_nand(&nor, &nand);
    lp0_raw_open(&raw, &nand);
    raw.epoch = base;
    lp0_dev_t d = {.send = put, .haptic = ok1, .contact = touch, .ecg = ecg, .set_time = tset, .log = &l, .raw = &raw, .safety = &s};
    d.info.battery_pct = 82;
    d.info.fw_minor = 2;
    d.info.flags = LP0_FLAG_SIMULATED | (charging ? LP0_FLAG_CHARGING : 0);
    static band_t b;
    band_init(&b, 50);
    b.temp_c100 = 3352;
    heart_t h = {0}, he = {0};
    uint8_t in[600];
    size_t n = 0;
    uint32_t k = 0;
    int16_t eb[32];
    int en = 0;
    bool was_live = false;
    for (;;) {
        struct pollfd q = {0, POLLIN, 0};
        if (poll(&q, 1, 31 / speed) > 0) {
            ssize_t g = read(0, in + n, sizeof in - n);
            if (g <= 0)
                return 0;
            n += (size_t)g;
            while (n >= 2 && n >= 2u + (in[0] | in[1] << 8)) {
                size_t z = in[0] | in[1] << 8;
                lp0_receive(&d, in + 2, z);
                memmove(in, in + 2 + z, n - 2 - z);
                n -= 2 + z;
            }
        }
        k++;
        d.now_ms = (uint32_t)((uint64_t)k * 1000 / LP0_PPG_HZ);
        now_s = k / LP0_PPG_HZ;
        d.info.uptime_s = now_s;
        d.unix_s = base + now_s;
        lp0_alarm_tick(&d);
        lp0_safety_tick(&s, d.now_ms, charging);
        bool live = lp0_ecg_tick(&d);
        lp0_log_pump(&d, 8);
        lp0_log_tick(&l);
        lp0_raw_tick(&raw);
        lp0_raw_pump(&d, 8);
        float light = 200000 - 1500 * ppg_wave((heart(&h, 1.0 / LP0_PPG_HZ, 62, 35), SINCE(h, 62))) + 60 * gauss();
        float az = 1 + 0.01f * gauss();
        band_in_t i = {.t_ms = d.now_ms, .light = light, .acc = {0, 0, az},
                       .flags = BAND_LIGHT | BAND_DC | BAND_ACC | BAND_SIM | (charging ? BAND_CHARGING : 0)};
        unsigned out = band_push(&b, &i);
        bool record = d.raw_on && !charging;
        if (record) {
            lp0_raw_ppg(&raw, d.now_ms, (uint32_t)light);
            lp0_raw_acc(&raw, d.now_ms, 0, 0, az);
        }
        if (was_live && !live)
            lp0_raw_flush(&raw);
        was_live = live;
        if ((d.stream & LP0_STREAM_PPG) && !charging) {
            uint32_t z[2] = {d.now_ms, (uint32_t)light};
            lp0_event(&d, LP0_EVT_PPG, (uint8_t *)z, sizeof z);
        }
        if (d.stream & LP0_STREAM_COLOR) {
            uint32_t z[4] = {d.now_ms, (uint32_t)light, 2 * (uint32_t)light, 3 * (uint32_t)light};
            lp0_event(&d, LP0_EVT_COLOR, (uint8_t *)z, sizeof z);
        }
        if ((out & BAND_OUT_HRV) && (d.stream & LP0_STREAM_VITALS)) {
            lp0_hrv_event_t e = {base + now_s, (uint16_t)(b.hrv.hr * 10), (uint16_t)(b.hrv.rmssd * 10), (uint16_t)(b.hrv.sdnn * 10),
                                 (uint8_t)b.hrv.pnn50, b.hrv.beats, b.hrv.good_pct};
            uint8_t o[LP0_HRV_EVENT_SIZE];
            lp0_hrv_event_pack(&e, o);
            lp0_event(&d, LP0_EVT_HRV, o, sizeof o);
        }
        if ((out & BAND_OUT_SECOND) && (d.stream & LP0_STREAM_VITALS)) {
            lp0_vitals_t x;
            band_vitals(&b, &x);
            x.time = base + now_s;
            x.battery_pct = 82;
            uint8_t o[LP0_VITALS_SIZE];
            lp0_vitals_pack(&x, o);
            lp0_event(&d, LP0_EVT_VITALS, o, sizeof o);
        }
        if (!live)
            en = 0;
        else
            for (int j = 0; j < LP0_ECG_HZ / LP0_PPG_HZ; j++) {
                heart(&he, 1.0 / LP0_ECG_HZ, 62, 25);
                eb[en++] = (int16_t)(1000 * (ecg_wave((float)(he.t - he.beat), 60.0f / 62) + 0.01f * gauss()));
                if (en == 32) {
                    lp0_event(&d, LP0_EVT_ECG, (uint8_t *)eb, 64);
                    if (record)
                        lp0_raw_ecg(&raw, d.now_ms, eb, 32);
                    en = 0;
                }
            }
    }
}
