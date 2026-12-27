/* SPDX-License-Identifier: Apache-2.0
 * The ADPD4101 driver against a model of the chip, decoding the real I2C bytes. The model is written from the
 * datasheet (Rev 0; "p.N") and from the board's net list (band-hw/DESIGN.md), not from the driver's constants.
 * It proves the driver's logic, not the chip: nothing here has touched silicon.
 * The idea and parts of the model follow loop0 firmware/tests/test_adpd4100.c,
 * Copyright 2026 Het Bhavsar (Apache-2.0). CHANGED: rewritten for I2C, our pins, float mode and our checks. */
#include "chip_model.h"

static adpd4101_t d;
static void fresh(double green) {
    world(green);
    memset(&d, 0, sizeof d);
    d.bus = (adpd4101_bus_t){bus_write, bus_write_read, nap, pulse, NULL};
}
static void limits(const char *what) {
    CHECK(c.max_led[GREEN] <= 100.001, "%s: green %.1f mA per LED", what, c.max_led[GREEN]);
    CHECK(c.max_led[RED] <= 50.001 && c.max_led[IR] <= 50.001, "%s: red %.1f IR %.1f mA", what, c.max_led[RED], c.max_led[IR]);
    CHECK(c.max_total <= 400.001, "%s: total %.0f mA", what, c.max_total);
    CHECK(c.max_float_total <= 50.001, "%s: float total %.1f mA", what, c.max_float_total);
    /* LED capacitors: one burst may take what 8 pulses of 2 us at 200 mA take (version B: 24 uF, droop budget 0.32 V),
     * or 16 on version A, and in float mode half the pulses at the float current */
    double cap = fmax(ADPD_PULSES * 200 * 2., ADPD_FLOAT_REPEATS / 2 * ADPD_FLOAT_TOTAL_MAX_MA * (double)ADPD_FLOAT_LED_WIDTH) * 1.13;
    CHECK(c.max_burst_nc <= cap, "%s: one burst takes %.0f nC, limit %.0f", what, c.max_burst_nc, cap);
    /* a change of the settings may bring the next burst early; refilling must still ask little of the boost converter */
    double refill = c.min_rest < 1 ? c.max_burst_nc * 1e-6 / c.min_rest : 0; /* mA */
    CHECK(refill < 5, "%s: %.1f mA to refill the LED capacitors in %.1f ms", what, refill, 1e3 * c.min_rest);
    CHECK(c.nc_led == 0, "%s: current into an output that is not connected", what);
    CHECK(!c.bad_frames && !c.late_writes && !c.bad_optics, "%s: %d bad frames, %d writes while running, %d wrong slot setups",
          what, c.bad_frames, c.late_writes, c.bad_optics);
}
/* like the firmware: wait for the data-ready edge on GPIO0, at most 100 ms */
static void step(void) {
    int seen = c.int_edges;
    for (int i = 0; i < 400 && c.int_edges == seen; i++)
        advance(0.25e-3);
}
/* run PPG for some seconds; returns samples */
static int run_ppg(double seconds, float *last, int *changes, float *worst_err, double want_ctr) {
    float g;
    int n = 0, settle = 0;
    uint16_t ep = d.epoch;
    for (int i = 0; i < (int)(seconds * 32); i++) {
        step();
        CHECK(adpd4101_poll(&d) == 0, "poll");
        if (adpd4101_ppg(&d, &g))
            continue;
        n++;
        if (last)
            *last = g;
        if (++settle > 3 && worst_err && d.ppg_peak < 0.9f) {
            float e = fabsf(g / (float)(want_ctr * ADPD_NORM_PER_CTR) - 1);
            if (e > *worst_err)
                *worst_err = e;
        }
        CHECK(adpd4101_agc(&d) == 0, "ladder");
        if (d.epoch != ep) {
            ep = d.epoch;
            settle = 0;
            if (changes)
                ++*changes;
        }
    }
    return n;
}

int main(void) {
    int16_t uv[128];
    float g;

    /* start-up, faults */
    fresh(0.03);
    CHECK(adpd4101_init(&d) == 0 && c.resets == 1, "start-up");
    CHECK(!(c.r[0x10] & 1), "must not run by itself");
    CHECK(!(c.r[0x0B] & 0x400) && c.r[0x22] == 0x0002 && c.r[0x23] == 0x0002 && c.r[0x26] == 0, "GPIO after calibration: %04x %04x %04x", c.r[0x22], c.r[0x23], c.r[0x26]);
    CHECK(c.r[0x20] == 0x0022 && c.r[0x21] == 0x0004, "INPUT_SLEEP %04x INPUT_CFG %04x", c.r[0x20], c.r[0x21]);
    fresh(0.03);
    c.r[8] = 0x02C0;
    CHECK(adpd4101_init(&d) == ADPD_WRONG_CHIP && !c.resets, "wrong chip");
    fresh(0.03);
    c.bus_dead = 1;
    CHECK(adpd4101_init(&d) == ADPD_BUS, "dead bus");
    fresh(0.03);
    c.stuck = 1;
    CHECK(adpd4101_init(&d) == ADPD_NOT_SET, "writes that do not arrive");
    fresh(0.03);
    c.no_pulse = 1;
    CHECK(adpd4101_init(&d) == ADPD_CLOCK, "no time stamp");
    fresh(0.03);
    c.lf = 0.5e6;
    CHECK(adpd4101_init(&d) == ADPD_CLOCK, "clock far out of range");
    for (double lf = .88; lf < 1.13; lf += .08)
        for (double hf = .9; hf < 1.11; hf += .1)
            for (int two = 0; two < 2; two++) {
                fresh(0.03);
                c.lf = lf * 1e6;
                c.hf = hf * 32e6;
                CHECK(adpd4101_init(&d) == 0, "start with clocks %.2f %.2f", lf, hf);
                CHECK(fabs(trim32() / 32e6 - 1) < .003, "32 MHz off by %.2f%%", 100 * (trim32() / 32e6 - 1));
                CHECK(adpd4101_run(&d, two ? ADPD_PPG_ECG : ADPD_PPG) == 0, "run");
                double hz = c.lf / ((uint32_t)c.r[0x0E] << 16 | c.r[0x0D]), want = two ? 256 : 32;
                CHECK(fabs(hz / want - 1) < 3e-4, "%.3f Hz, wanted %.0f", hz, want);
                CHECK(c.r[0x14] == (two ? 4 : 1), "interrupt enable %04x", c.r[0x14]);
            }

    /* one failed transfer anywhere in a configuration: the driver must not believe it is running */
    for (int mode = 0; mode < 2; mode++) {
        adpd4101_mode_t m = mode ? ADPD_PPG_ECG : ADPD_PPG;
        for (int k = 1; k < 400; k++) {
            fresh(0.03);
            adpd4101_init(&d);
            c.fail_after = k;
            int e = adpd4101_run(&d, m);
            if (!e) {
                CHECK(k > 20, "run() succeeded although transfer %d failed", k);
                break;
            }
            CHECK(d.mode == ADPD_STOP && d.failed, "transfer %d failed: mode %d, failed %d", k, d.mode, d.failed);
            c.fail_after = 0;
            CHECK(adpd4101_init(&d) == 0 && !d.failed && adpd4101_run(&d, m) == 0 && (c.r[0x10] & 1), "no recovery after transfer %d", k);
        }
        fresh(0.001); /* the ladder changes settings: same rule */
        adpd4101_init(&d);
        adpd4101_run(&d, ADPD_PPG);
        for (int i = 0; i < 64; i++) {
            step();
            adpd4101_poll(&d);
            adpd4101_agc(&d);
        }
        int seen = 0;
        for (int i = 0; i < 640 && !seen; i++) {
            step();
            adpd4101_poll(&d);
            uint16_t ep = d.epoch;
            c.fail_after = 5;
            int e = adpd4101_agc(&d);
            c.fail_after = 0;
            if (e) {
                CHECK(d.failed && d.mode == ADPD_STOP && d.epoch != ep, "ladder failure not marked");
                seen = 1;
            }
        }
        CHECK(seen, "the ladder never had to change");
    }

    /* light: all skin levels, the ladder, normalisation, limits */
    static const double SKIN[] = {0.001, 0.002, 0.005, 0.01, 0.02, 0.03, 0.05, 0.1, 0.3, 1, 3};
    for (unsigned s = 0; s < sizeof SKIN / sizeof *SKIN; s++) {
        fresh(SKIN[s]);
        CHECK(adpd4101_init(&d) == 0 && adpd4101_run(&d, ADPD_PPG) == 0, "start");
        int changes = 0, late = 0;
        float last = 0, err = 0;
        int n = run_ppg(60, &last, &changes, &err, SKIN[s]);
        int edges = c.int_edges;
        n = run_ppg(60, &last, &late, &err, SKIN[s]);
        CHECK(abs(n - 1920) <= 20, "32 Hz expected, got %d in 60 s", n);
        CHECK(abs((c.int_edges - edges) - n) <= 2, "data-ready edges %d for %d samples", c.int_edges - edges, n);
        double nc = c.led_nc;
        c.min_rest = 1;
        run_ppg(10, NULL, NULL, NULL, 0);
        double gap = 1. / (32 * (d.level == ADPD_TIA100 ? 1 : ADPD_BURSTS)); /* the second burst only for a weak signal */
        CHECK(fabs(c.min_rest / gap - 1) < .1, "skin %.3f, level %d: bursts %.1f ms apart, not %.1f", SKIN[s], d.level, 1e3 * c.min_rest, 1e3 * gap);
        printf("  LED charge %.0f uA average\n", (c.led_nc - nc) * 1e-3 / 10);
        CHECK(late == 0, "skin %.3f: ladder still moving after 60 s (%d changes)", SKIN[s], late);
        CHECK(err < 0.03f, "skin %.3f: normalised output off by %.1f%%", SKIN[s], 100 * err);
        CHECK(d.ppg_peak < .81f, "skin %.3f: level %.2f", SKIN[s], d.ppg_peak);
        CHECK(c.max_led[RED] == 0 && c.max_led[IR] == 0, "red or IR lit in the heart-rate mode");
        CHECK((SKIN[s] < 0.0017) == (d.level == ADPD_FLOAT), "skin %.3f: level %d", SKIN[s], d.level);
        limits("ladder");
        printf("  skin %.3f uA/mA: %s, %.1f mA per LED, %4.1f%% of range, out %.0f (error %.1f%%), %d changes\n", SKIN[s],
               d.level == ADPD_FLOAT ? "float" : d.level == ADPD_TIA200 ? "200k " : "100k ", c.ma[GREEN] / 2,
               100 * d.ppg_peak, last, 100 * err, changes);
    }
    /* no oscillation anywhere across the two thresholds, and after the light level jumps */
    int worst = 0;
    for (double ctr = 0.0006; ctr < 4; ctr *= 1.13) {
        fresh(ctr);
        adpd4101_init(&d);
        adpd4101_run(&d, ADPD_PPG);
        int late = 0;
        run_ppg(60, NULL, NULL, NULL, 0);
        run_ppg(30, NULL, &late, NULL, 0);
        if (late > worst)
            worst = late;
        CHECK(!late, "ctr %.4f oscillates: %d changes", ctr, late);
        c.ctr[GREEN] = ctr * 3;
        run_ppg(60, NULL, NULL, NULL, 0);
        late = 0;
        run_ppg(30, NULL, &late, NULL, 0);
        CHECK(!late, "ctr %.4f after x3: %d changes", ctr, late);
        c.ctr[GREEN] = ctr / 3;
        run_ppg(60, NULL, NULL, NULL, 0);
        late = 0;
        run_ppg(30, NULL, &late, NULL, 0);
        CHECK(!late, "ctr %.4f after /9: %d changes", ctr, late);
        limits("sweep");
    }
    printf("  ladder sweep: most changes after settling %d\n", worst);
    /* float mode cancels ambient light, and leaves float when the ambient light eats the range */
    fresh(0.001);
    adpd4101_init(&d);
    adpd4101_run(&d, ADPD_PPG);
    float out0 = 0, out1 = 0, out2 = 0;
    run_ppg(40, &out0, NULL, NULL, 0);
    CHECK(d.level == ADPD_FLOAT, "not in float mode");
    c.ambient = 0.05; /* uA: about 1.3 pC per channel in 50 us, more than the signal */
    run_ppg(5, &out1, NULL, NULL, 0);
    CHECK(d.level == ADPD_FLOAT && fabsf(out1 / out0 - 1) < 0.005f, "ambient not cancelled: %.0f -> %.0f", out0, out1);
    c.ambient = 0.3; /* dark pulses now near the top of the ADC */
    int changes = 0;
    run_ppg(30, &out2, &changes, NULL, 0);
    CHECK(d.level == ADPD_TIA200 && changes == 1, "strong light: level %d, %d changes in 30 s", d.level, changes);
    CHECK(fabsf(out2 / out0 - 1) < 0.02f, "output after leaving float %.0f, was %.0f", out2, out0);
    limits("ambient");

    /* recording: rates, sizes, electrodes far apart in voltage; float level is left first */
    fresh(0.001);
    adpd4101_init(&d);
    adpd4101_run(&d, ADPD_PPG);
    run_ppg(40, NULL, NULL, NULL, 0);
    uint16_t ep = d.epoch;
    CHECK(adpd4101_run(&d, ADPD_PPG_ECG) == 0 && d.level == ADPD_TIA200 && d.epoch != ep, "ECG leaves float mode");
    for (int dc = -400; dc <= 400; dc += 100)
        for (int amp = 0; amp <= 2000; amp += 1000) {
            fresh(0.03);
            adpd4101_init(&d);
            c.uv = amp;
            c.dc = dc * 1e-3;
            c.touched[0] = true;
            adpd4101_run(&d, ADPD_PPG);
            adpd4101_learn_open(&d); /* a hand on IN7 only: open is still learned for IN8 */
            c.touched[0] = false;
            adpd4101_learn_open(&d);
            c.touched[0] = true;
            CHECK(adpd4101_run(&d, ADPD_PPG_ECG) == 0, "ecg run");
            int n = 0, lo = 0, hi = 0, light = 0;
            double from = c.t; /* the bus takes time too: rates are against the chip's time */
            for (int i = 0; i < 32 * 20; i++) {
                step();
                CHECK(adpd4101_poll(&d) == 0, "poll");
                if (i == 100)
                    c.touched[1] = true;
                if (i == 90)
                    CHECK(adpd4101_contact(&d) == 0, "no finger yet");
                if (i == 112)
                    CHECK(adpd4101_contact(&d) == 1, "finger seen within 0.4 s");
                if (i == 500)
                    c.touched[1] = false;
                if (i == 512)
                    CHECK(adpd4101_contact(&d) == 0, "lift seen within 0.4 s");
                light += adpd4101_ppg(&d, &g) == 0;
                int got = adpd4101_ecg_uv(&d, uv, 128);
                n += got;
                for (int j = 0; j < got && i > 200 && i < 600; j++) {
                    lo = uv[j] < lo ? uv[j] : lo;
                    hi = uv[j] > hi ? uv[j] : hi;
                }
            }
            CHECK(d.ecg_high == (abs(dc) >= 100), "%d mV apart: coarse setting %d", dc, d.ecg_high);
            double secs = c.t - from;
            /* lost: 0.25 s at the start, and as much again after a switch to the coarse setting */
            CHECK(n <= 256 * secs + 8 && n >= 256 * secs - (d.ecg_high ? 160 : 80), "256 Hz expected, got %d in %.2f s", n, secs);
            CHECK(fabs(light - 32 * secs) <= 6, "light keeps running, got %d in %.2f s", light, secs);
            CHECK(fabs((hi - lo) / 2. - amp) <= (d.ecg_high ? 32 : 10) + .03 * amp, "%d mV apart, %d uV read as %.1f", dc, amp, (hi - lo) / 2.);
            limits("ecg");
        }
    /* buffer overflow is reported and recovered */
    nap(0, 3000);
    CHECK(adpd4101_poll(&d) == ADPD_LOST, "overflow reported");
    step();
    CHECK(adpd4101_poll(&d) == 0, "running again");
    adpd4101_run(&d, ADPD_PPG);
    CHECK(c.r[0x10] == 1 && c.r[0x103] == 0x5002, "ECG part must be off");
    adpd4101_run(&d, ADPD_STOP);
    nap(0, 500);
    CHECK(!(c.r[0x10] & 1) && c.r[0x14] == 0, "stopped");

    /* colour mode: green, red, infrared in turn, raw values only */
    for (unsigned s = 0; s < sizeof SKIN / sizeof *SKIN; s++) {
        fresh(SKIN[s]);
        adpd4101_init(&d);
        adpd4101_run(&d, ADPD_PPG);
        run_ppg(30, NULL, NULL, NULL, 0);
        CHECK(adpd4101_run(&d, ADPD_COLOR) == 0, "colour");
        int n = 0;
        for (int i = 0; i < 64; i++) {
            step();
            adpd4101_poll(&d);
            n += !adpd4101_ppg(&d, &g);
            CHECK(!adpd4101_agc(&d), "no ladder in colour mode");
        }
        CHECK(n > 55 && d.color[0] && d.color[1] && d.color[2], "colour values %u %u %u", (unsigned)d.color[0], (unsigned)d.color[1], (unsigned)d.color[2]);
        CHECK(c.max_led[RED] > 0 && c.max_led[IR] > 0, "red and IR never lit");
        limits("colour");
        CHECK(adpd4101_run(&d, ADPD_PPG) == 0, "back");
        run_ppg(2, NULL, NULL, NULL, 0);
        CHECK(c.ma[RED] == 0 && c.ma[IR] == 0 && c.ma[GREEN] > 0, "green only again");
        limits("back from colour");
    }

    /* bench tune */
    fresh(0.05);
    adpd4101_init(&d);
    int k = adpd4101_tune(&d);
    CHECK(abs(k - (int)lround(16.625 * 32)) <= 1, "integrator start %d", k);
    CHECK(d.integ == k && c.r[0x10B] == k, "the result must be in use");

    printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
