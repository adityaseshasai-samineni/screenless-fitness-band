/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0 (firmware/tests/test_health.c).
 * CHANGED for the DIY Band firmware (2026-12): 32 Hz; the reference rate comes from lib/hr; motion-cancelling tests removed
 * with lp0_clean; the last printf fixed (%2$d without %1$d aborts on glibc). */
/* Pulse, variability, motion cancelling and sleep, on made-up signals. They show that the code does what it says.
 * They do not show how well it works on a real wrist. */
#include "hr.h"
#include "lp0_health.h"
#include "sim.h"
#include <stdio.h>
static int bad, done;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        done++;                                                                                                        \
        if (!(c)) {                                                                                                    \
            bad++;                                                                                                     \
            printf("FAILED %s:%d ", __FILE__, __LINE__);                                                               \
            printf(__VA_ARGS__);                                                                                       \
            puts("");                                                                                                  \
        }                                                                                                              \
    } while (0)
static lp0_hrv_t H;
static hr_t W;
static float rate, base;
static bool started;
static void rate_reset(void) {
    hr_init(&W);
    rate = 0;
    started = false;
}
static bool hrv(float v, bool still) { /* as in band.c: our heart rate is the reference */
    static const float acc[3] = {0, 0, 1};
    if (!started)
        base = v, started = true;
    float x[HR_NCH];
    for (int k = 0; k < HR_NCH; k++)
        x[k] = v - base;
    hr_out_t o;
    if (hr_process_sample(&W, x, acc, &o))
        rate = o.conf >= 0.5f ? o.hr : 0;
    return lp0_hrv_push(&H, v, still, rate);
}
/* a run of minutes; returns the mean rmssd, and the truth of the same beats in *truth */
static float minutes(int count, float bpm, float jitter, float noise, float *truth, float *hr, int *good) {
    heart_t h = {0};
    float s = 0, t = 0, r = 0, last = 0, was = 0;
    int c = 0, k = 0;
    memset(&H, 0, sizeof H);
    rate_reset();
    for (int i = 0; i < LP0_HRV_N * count; i++) {
        double b = h.beat;
        float ph = heart(&h, 1.0 / LP0_PPG_HZ, bpm, jitter);
        (void)ph;
        if (h.beat != b) { /* a beat has just ended: its length is known */
            last = (float)(h.beat - b) * 1000;
            if (was > 0) {
                t += (last - was) * (last - was);
                k++;
            }
            was = last;
        }
        if (hrv(200000 - 1500 * (ppg_wave(SINCE(h, bpm)) + noise * gauss()), true) && H.hr > 0) {
            s += H.rmssd;
            r += H.hr;
            c++;
        }
    }
    *truth = sqrtf(t / k);
    *hr = c ? r / c : 0;
    *good = c;
    return c ? s / c : 0;
}
static lp0_sleep_t Z;
static void lie(float minutes_, float every_min, bool pulse, float shake) { /* turns 30 degrees every so often */
    static float a;
    for (int i = 0; i < (int)(minutes_ * 60 * LP0_PPG_HZ); i++) {
        if (every_min > 0 && i % (int)(every_min * 60 * LP0_PPG_HZ) == 0)
            a = a > 0 ? 0 : 0.52f;
        float g[3] = {cosf(a) + shake * gauss(), 0.002f * gauss(), sinf(a) + shake * gauss()};
        lp0_sleep_push(&Z, g, pulse && i % LP0_PPG_HZ == 0);
        CHECK(isfinite(Z.angle) && isfinite(Z.enmo) && Z.enmo >= 0, "angle %f enmo %f", Z.angle, Z.enmo);
    }
}
int main(void) {
    float truth, hr;
    int good;
    for (int bpm = 40; bpm <= 140; bpm += 20) {
        float r = minutes(5, bpm, 20, 0.01f, &truth, &hr, &good);
        printf("variability at %3d bpm: true %4.1f ms, read %4.1f ms, pulse %5.1f, %d of 5 minutes good\n", bpm, truth, r, hr, good);
        CHECK(good >= 4 && fabsf(hr - bpm) < 1.0f, "pulse %.1f of %d, good %d", hr, bpm, good);
        CHECK(fabsf(r - truth) < 0.15f * truth + 2, "rmssd %.1f, true %.1f", r, truth);
    }
    for (int bpm = 160; bpm <= 210; bpm += 10) { /* past its limit it must stay silent, not guess */
        float r = minutes(5, bpm, 20, 0.01f, &truth, &hr, &good);
        CHECK(good == 0 && r == 0, "%d bpm gave rmssd %.1f at %.1f bpm", bpm, r, hr);
    }
    for (int j = 0; j <= 80; j += 20) {
        float r = minutes(10, 60, j, 0.01f, &truth, &hr, &good);
        printf("variability at 60 bpm: true %5.1f ms, read %5.1f ms, %d of 10 minutes good\n", truth, r, good);
        CHECK(good >= 9 && fabsf(r - truth) < 0.15f * truth + 3, "rmssd %.1f, true %.1f", r, truth);
    }
    memset(&H, 0, sizeof H); /* nothing to find, and nothing at all */
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < LP0_HRV_N * 5; i++)
            if (hrv(200000 + (k ? 0 : 300 * gauss()), true))
                CHECK(H.rmssd == 0 && H.hr == 0, "%s gave %.0f bpm, rmssd %.0f", k ? "a flat line" : "noise", H.hr, H.rmssd);
    { /* moved for 30 s of the minute: no number */
        heart_t h = {0};
        for (int i = 0; i < LP0_HRV_N; i++) {
            heart(&h, 1.0 / LP0_PPG_HZ, 60, 20);
            hrv(200000 - 1500 * ppg_wave(SINCE(h, 60)), i > LP0_HRV_N / 2);
        }
        CHECK(H.rmssd == 0 && H.good_pct < 60, "moving gave rmssd %.0f, %d%% good", H.rmssd, H.good_pct);
    }
    lp0_sleep_reset(&Z);
    lie(4.8f, 0, true, 0.002f);
    CHECK(!Z.asleep, "asleep before 5 minutes");
    lie(1, 0, true, 0.002f);
    CHECK(Z.asleep, "still for 6 minutes, not asleep");
    lie(1, 0.5f, true, 0.02f);
    CHECK(!Z.asleep, "turning over, still asleep");
    lie(30, 2, true, 0.02f);
    CHECK(!Z.asleep, "turning every 2 minutes counted as sleep");
    lp0_sleep_reset(&Z);
    lie(60, 0, false, 0.001f);
    CHECK(!Z.asleep, "a band lying on a table fell asleep");
    { /* below 1 g, where Ambiq's own formula fails */
        float g[3] = {0, 0, 0.98f};
        lp0_sleep_reset(&Z);
        for (int i = 0; i < 5 * LP0_PPG_HZ; i++)
            lp0_sleep_push(&Z, g, true);
        CHECK(Z.enmo == 0 && fabsf(Z.angle - 90) < 0.1f, "0.98 g gave enmo %f angle %f", Z.enmo, Z.angle);
    }
    printf("sleep: starts after 5 still minutes, ends on a turn, never without a pulse\n");
    printf("health: %d checks, %d failed\n", done, bad);
    return bad != 0;
}
