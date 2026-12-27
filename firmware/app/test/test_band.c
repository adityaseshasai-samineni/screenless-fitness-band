/* SPDX-License-Identifier: Apache-2.0
 * The fusion engine (src/band.c) on made-up signals: the contact gate, gaps, stale numbers. Made-up light says what the
 * code does, not how well it works on a wrist. */
#include "band.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int all, bad;
#define CHECK(c, ...)                        \
    do {                                     \
        all++;                               \
        if (!(c) && ++bad < 20) {            \
            printf("FAILED line %d: ", __LINE__); \
            printf(__VA_ARGS__);             \
            printf("\n");                    \
        }                                    \
    } while (0)
#define PI_F 3.14159265f
static float g(void) {
    float s = 0;
    for (int i = 0; i < 12; i++)
        s += (float)rand() / RAND_MAX;
    return s - 6;
}
#define DC (2e5f * level)
static float level = 1; /* light level: changes when the band comes off */
static band_t b;
typedef struct {
    /* light: a pulse of this perfusion (peak / DC) with noise (as a share of the pulse height), plus others */
    float perf, noise, raw_noise, flicker, drift;
    int move; /* 0 still, 1 shaken, 2 carried at a walk */
} scene_t;
typedef struct {
    int win, ok, conf, stale;
    double err;
} res_t;
static uint32_t idx;
static double phase, rr = 1, walk;
static void start(int seed) {
    srand((unsigned)seed * 13u + 5u);
    band_init(&b, 50);
    idx = 0;
    phase = walk = 0;
}
static res_t play(scene_t s, float seconds, float bpm) {
    res_t r = {0};
    for (int i = 0; i < (int)(seconds * 32); i++, idx++) {
        band_in_t in = {.t_ms = idx * 1000 / 32, .flags = BAND_LIGHT | BAND_ACC | BAND_DC};
        float t = idx / 32.0f, x = DC;
        float a[3] = {.002f * g(), .002f * g(), 1 + .002f * g()};
        if (s.move == 1)
            a[0] = .3f * g(), a[1] = .3f * g();
        if (s.move == 2)
            a[2] = 1 + .3f * sinf(2 * PI_F * 1.8f * t) + .02f * g(), a[0] = .15f * sinf(2 * PI_F * .9f * t);
        phase += 1.0 / 32;
        if (phase >= rr) {
            phase -= rr;
            rr = 60 / bpm + .02 * g();
        }
        if (s.perf > 0) {
            float p = (float)phase * bpm / 60, u = (p - .18f) / .09f, v = (p - .48f) / .12f, amp = DC * s.perf;
            x += -amp * (expf(-.5f * u * u) + .35f * expf(-.5f * v * v)) + amp * s.noise * g();
        }
        walk = .99 * walk + 30 * g();
        x += s.raw_noise * g() + s.flicker * sinf(2 * PI_F * (1.1f + .4f * sinf(t / 7)) * t) + s.drift * (float)walk;
        in.light = x;
        memcpy(in.acc, a, sizeof a);
        if (band_push(&b, &in) & BAND_OUT_WINDOW) {
            r.win++;
            r.ok += b.hr_ok;
            r.conf += b.win.conf >= 0.5f;
            if (b.hr_ok)
                r.err += fabs(b.win.hr - bpm);
        }
    }
    return r;
}
static res_t many(scene_t s, float seconds) {
    res_t t = {0};
    for (int seed = 0; seed < 10; seed++) {
        start(seed);
        res_t r = play(s, seconds, 55 + seed * 5);
        t.win += r.win, t.ok += r.ok, t.conf += r.conf, t.err += r.err;
    }
    return t;
}

int main(void) {
    /* ---- nothing on the other side of the LEDs: no heart rate may get through */
    static const struct {
        const char *name;
        scene_t s;
    } OFF[] = {
        {"flat line, still", {.move = 0}},
        {"noise, on a table", {.raw_noise = 200}},
        {"drifting light, on a table", {.raw_noise = 30, .drift = 1}},
        {"noise, shaken", {.raw_noise = 200, .move = 1}},
        {"noise, carried at a walk", {.raw_noise = 200, .move = 2}},
        {"flickering room light, shaken", {.raw_noise = 200, .flicker = 400, .move = 1}},
        {"drifting light, shaken", {.drift = 1, .move = 1}},
    };
    for (unsigned k = 0; k < sizeof OFF / sizeof *OFF; k++) {
        res_t r = many(OFF[k].s, 600);
        printf("  off the wrist, %-30s hr.c confident %4.1f%%, let through %d of %d\n", OFF[k].name, 100.0 * r.conf / r.win, r.ok, r.win);
        CHECK(r.ok <= r.win / 200, "%s: %d false of %d", OFF[k].name, r.ok, r.win);
    }
    /* ---- a weak pulse on a still wrist must come through: perfusion 0.2 to 0.5 % */
    static const float PERF[] = {0.002f, 0.003f, 0.005f}, NOISE[] = {0.25f, 0.5f};
    for (int p = 0; p < 3; p++)
        for (int n = 0; n < 2; n++) {
            res_t r = many((scene_t){.perf = PERF[p], .noise = NOISE[n]}, 600);
            printf("  still wrist, perfusion %.1f%%, noise %.2f of the pulse: %4.1f%% let through, error %.1f bpm\n",
                   100 * PERF[p], NOISE[n], 100.0 * r.ok / r.win, r.ok ? r.err / r.ok : 0);
            CHECK(r.ok > r.win * 8 / 10 && r.err / r.ok < 2, "weak pulse rejected: %d of %d", r.ok, r.win);
        }
    { /* the limit, reported and not asserted as good: noise as large as the pulse */
        res_t r = many((scene_t){.perf = 0.003f, .noise = 1}, 600);
        printf("  LIMIT: noise as large as the pulse: hr.c confident %.0f%%, the gate lets %.0f%% through\n", 100.0 * r.conf / r.win, 100.0 * r.ok / r.win);
    }
    /* ---- exercise: an hour of movement without one still window must keep its heart rate */
    start(7);
    play((scene_t){.perf = 0.005f, .noise = 0.1f}, 60, 100);
    res_t hour = play((scene_t){.perf = 0.005f, .noise = 0.1f, .move = 2}, 3600, 140);
    printf("  an hour of exercise after a still minute: %.1f%% let through, error %.1f bpm\n", 100.0 * hour.ok / hour.win, hour.err / (hour.ok ? hour.ok : 1));
    CHECK(hour.ok > hour.win * 8 / 10, "exercise heart rate lost: %d of %d", hour.ok, hour.win);
    /* ---- taken off while moving: the light level changes, and the number must go at once */
    for (int k = 0; k < 2; k++) {
        start(8);
        play((scene_t){.perf = 0.005f, .noise = 0.1f}, 60, 70);
        CHECK(b.worn, "not worn after a still minute");
        level = k ? 3.0f : 0.3f;
        play((scene_t){.raw_noise = 200, .move = 1}, 12, 70);
        res_t off = play((scene_t){.raw_noise = 200, .move = 1}, 600, 70);
        CHECK(off.ok == 0 && !b.worn, "taken off while shaken, level x%.1f: %d windows", (double)level, off.ok);
        level = 1;
    }
    { /* the known hole, reported: carried on at exactly the same light level, never still */
        start(9);
        play((scene_t){.perf = 0.004f, .noise = 0.25f}, 120, 70);
        res_t r = play((scene_t){.raw_noise = 200, .move = 1}, 600, 70);
        printf("  LIMIT: taken off at the same light level and shaken without a pause: %d of %d let through\n", r.ok, r.win);
    }
    start(1);
    play((scene_t){.perf = 0.004f, .noise = 0.25f}, 120, 70);
    play((scene_t){.raw_noise = 200}, 20, 70);
    res_t after = play((scene_t){.raw_noise = 200, .move = 1}, 120, 70);
    CHECK(after.ok == 0, "put on a table, then carried: %d windows", after.ok);
    { /* worn, then moving with the pulse still there: a number is allowed */
        start(2);
        play((scene_t){.perf = 0.005f, .noise = 0.1f}, 120, 80);
        res_t r = play((scene_t){.perf = 0.005f, .noise = 0.1f, .move = 2}, 40, 80);
        CHECK(r.ok > r.win / 2, "moving right after a confirmed still pulse: %d of %d", r.ok, r.win);
    }

    /* ---- gaps */
    start(3);
    play((scene_t){.perf = 0.005f, .noise = 0.1f}, 200, 70);
    CHECK(b.hr_ok && b.rmssd_ms > 0, "no HRV before the gap");
    int n0 = b.hrv.n;
    idx += 1; /* one sample missing: 62 ms between two, more than 1.5 periods */
    play((scene_t){.perf = 0.005f, .noise = 0.1f}, 1.0f / 32, 70);
    CHECK(b.hrv.n <= 1 && n0 > 1, "one missing sample must restart HRV (%d, was %d)", b.hrv.n, n0);
    CHECK(b.running && b.hr_ok, "a short gap keeps the heart rate");
    idx += 10 * 32; /* ten seconds */
    play((scene_t){.perf = 0.005f, .noise = 0.1f}, 1.0f / 32, 70);
    CHECK(!b.hr_ok && b.win.hr == 0 && b.rmssd_ms == 0, "a number survived a 10 s gap");
    res_t r = play((scene_t){.perf = 0.005f, .noise = 0.1f}, 7, 70);
    CHECK(r.win == 0, "a window from before a long gap");

    /* ---- charging, LEDs off: nothing stale */
    start(4);
    play((scene_t){.perf = 0.005f, .noise = 0.1f}, 180, 70);
    lp0_vitals_t v;
    band_vitals(&b, &v);
    CHECK(v.hr_x10 > 650 && v.hr_x10 < 750 && (v.flags & LP0_FLAG_WORN), "vitals %u flags %u", v.hr_x10, v.flags);
    for (int f = 0; f < 2; f++) {
        band_in_t in = {.t_ms = idx++ * 1000 / 32, .light = DC, .flags = (uint16_t)(BAND_LIGHT | BAND_DC | (f ? BAND_OFF : BAND_CHARGING))};
        band_push(&b, &in);
        band_vitals(&b, &v);
        CHECK(!v.hr_x10 && !v.rmssd_ms && !(v.flags & LP0_FLAG_WORN), "stale: hr %u rmssd %u flags %u", v.hr_x10, v.rmssd_ms, v.flags);
    }

    /* ---- a change of light setting (epoch) is no step into the filters; HRV starts again */
    start(5);
    play((scene_t){.perf = 0.005f, .noise = 0.1f}, 120, 70);
    band_in_t in = {.t_ms = idx++ * 1000 / 32, .light = DC * 1.5f, .flags = BAND_LIGHT | BAND_DC, .epoch = 1};
    float was = b.last;
    band_push(&b, &in);
    CHECK(fabsf(b.last - was) < 1.0f && b.hrv.n <= 1, "epoch: step %.0f, hrv.n %d", (double)(b.last - was), b.hrv.n);

    /* ---- ECG through the engine: 60 beats a minute, 256 Hz, microvolts */
    band_ecg_start(&b);
    int beats = 0;
    for (int i = 0; i < 256 * 30; i += 32) {
        int16_t uv[32];
        for (int j = 0; j < 32; j++) {
            float t = ((i + j) % 256) / 256.0f, u = (t - .2f) / .01f, w = (t - .42f) / .045f;
            uv[j] = (int16_t)(1000 * (expf(-.5f * u * u) + .28f * expf(-.5f * w * w)));
        }
        beats += band_ecg(&b, uv, 32);
    }
    CHECK(beats >= 26 && beats <= 30 && fabsf(b.ecg.hr - 60) < 1, "ECG %d beats, %.1f", beats, (double)b.ecg.hr);

    /* ---- minute records */
    start(6);
    int minutes = 0;
    for (int i = 0; i < 32 * 250; i++, idx++) {
        band_in_t m = {.t_ms = idx * 1000 / 32, .light = DC, .flags = BAND_LIGHT | BAND_DC | BAND_ACC, .acc = {0, 0, 1}};
        unsigned o = band_push(&b, &m);
        if (o & BAND_OUT_MINUTE) {
            minutes++;
            CHECK(b.minute.hr_x10 == 0 && b.minute_ok == 0, "a flat line gave a minute HR");
        }
    }
    CHECK(minutes == 4, "%d minute records in 250 s", minutes);
    printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
