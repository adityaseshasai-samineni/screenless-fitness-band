/* SPDX-License-Identifier: Apache-2.0
 * A model of the ADPD4101 and of our board around it, written from the datasheet (Rev 0; "p.N") and the net list
 * (band-hw/DESIGN.md), not from the driver. Used by test_adpd4101.c and test_front.c.
 * The idea and parts follow loop0 firmware/tests/test_adpd4100.c, Copyright 2026 Het Bhavsar (Apache-2.0).
 * CHANGED: rewritten for I2C, our pins and float mode. */
#include "adpd4101.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad, all;
#define CHECK(c, ...)                              \
    do {                                           \
        all++;                                     \
        if (!(c) && bad++ < 40) {                  \
            printf("FAIL line %d: ", __LINE__);    \
            printf(__VA_ARGS__);                   \
            puts("");                              \
        }                                          \
    } while (0)

#define REGS 0x278
enum { GREEN, RED, IR, NC };
typedef struct {
    uint16_t r[REGS];
    uint8_t fifo[512];
    uint32_t sum[12][2], dsum[12][2]; /* decimation: block sums */
    int n, over;
    double t, next, lf, hf, stamp;
    long round;
    /* the world */
    double ctr[3];      /* uA of all four photodiodes per mA of LED current: green, red, IR */
    double ambient;     /* uA of all four photodiodes from room light */
    double uv, freq, dc;
    bool touched[2];
    int bus_dead, stuck, no_pulse, fail_after; /* fail_after: n-th transfer from now fails, once */
    /* what was seen */
    int resets, bad_frames, late_writes, int_edges, int_high;
    double max_led[4], max_total, max_float_total, nc_led; /* max_led per colour */
    double ma[3];       /* last optical slot A or C: per colour, sum of both LEDs */
    double max_burst_nc, min_rest, lit_at, led_nc;
    int float_slots, cont_slots, bad_optics;
} chip_t;
static chip_t c;

static void power_up(void) { /* reset values from the register tables */
    memset(c.r, 0, sizeof c.r);
    c.r[0x07] = 0x8FFF;
    c.r[0x08] = 0x02C2;
    c.r[0x09] = 0x0080;
    c.r[0x0B] = 0x02B2;
    c.r[0x0C] = 0x0012;
    c.r[0x0D] = 0x2710;
    for (int s = 0; s < 12; s++) {
        c.r[0x101 + 0x20 * s] = 0x40DA;
        c.r[0x10C + 0x20 * s] = 0x0001;
    }
    c.n = c.over = 0;
    c.next = 1e9;
}
static double trim32(void) { return c.hf * (0.80 + 0.40 * c.r[0x09] / 255); }
static void int_line(void) { /* GPIO0 = output of Interrupt X (p.52, p.86-87) */
    int high = (c.r[0x22] & 7) == 2 && (c.r[0x23] & 0x7F) == 0x02 && (c.r[0x01] & c.r[0x14]);
    if (high && !c.int_high)
        c.int_edges++;
    c.int_high = high;
}

static void slot(int s) {
    uint16_t *q = c.r + 0x100 + 0x20 * s, *g = c.r;
    int every = (q[0x12] >> 4 & 0x7F) + 1;
    if ((q[0] & 0x8000) && (c.round + 1) % every)
        return;
    int num_int = q[7] >> 8, repeat = q[7] & 0xFF, pulses = num_int * repeat;
    int path = q[1] & 0x1FF, mod_type = q[8] >> 12 & 3, min_period = q[8] & 0x3FF;
    int led_w = q[9] >> 8, led_off = q[9] & 0xFF, mod_w = q[12] >> 8, mod_off = q[12] & 0xFF;
    int integ_w = q[0x0A] & 0x1F;
    double integ_os = (q[0x0B] >> 5 & 0xFF) + (q[0x0B] & 31) / 32.0;
    int precon = q[3] >> 12 & 7, vc1 = q[3] & 3, vref = q[4] >> 8 & 3;
    double us = 32e6 / trim32(); /* a slow 32 MHz clock stretches every microsecond */

    /* LEDs: p.96. Four drivers, each with output A or B. Board: LED1A, LED2A green; LED1B, LED2B red;
     * LED3A, LED4A infrared; LED3B, LED4B not connected. */
    double col[4] = {0};
    int lit_drivers = 0;
    for (int drv = 0; drv < 4; drv++) {
        int f = q[5 + drv / 2] >> (drv % 2 * 8) & 0xFF;
        double ma = (f & 0x7F) * 200.0 / 127.0;
        if (ma == 0)
            continue;
        lit_drivers++;
        int colour = drv < 2 ? (f & 0x80 ? RED : GREEN) : (f & 0x80 ? NC : IR);
        col[colour] += ma;
        if (ma / 1 > c.max_led[colour])
            c.max_led[colour] = ma;
    }
    double total = col[0] + col[1] + col[2] + col[3];
    if (total > c.max_total)
        c.max_total = total;
    if (mod_type == 1 && total > c.max_float_total)
        c.max_float_total = total;
    c.nc_led += col[NC];
    /* charge that one burst takes from the LED capacitors, and the time they get to recharge */
    if (total > 0) {
        double lit = 0;
        for (int p = 0; p < pulses; p++)
            lit += !(mod_type == 1 && (q[0x0D] >> (12 + p % 4) & 1));
        double nc = lit * total * led_w * us;
        if (nc > c.max_burst_nc)
            c.max_burst_nc = nc;
        if (c.t - c.lit_at > 1e-3 && c.t - c.lit_at < c.min_rest)
            c.min_rest = c.t - c.lit_at;
        c.lit_at = c.t;
        c.led_nc += nc;
    }

    /* which input goes to which channel: p.90-91 */
    double share[2] = {0, 0}; /* share of the four photodiodes on channel 1 and 2 */
    int elec[2] = {-1, -1};   /* electrode input (5..8) seen by a channel */
    bool pair56 = false;
    for (int pair = 0; pair < 4; pair++) {
        int v = q[2] >> (4 * pair) & 15, first = -1, second = -1; /* channel of the odd and the even input */
        switch (v) {
        case 1: first = 0; break;
        case 2: first = 1; break;
        case 3: second = 0; break;
        case 4: second = 1; break;
        case 5: first = 0, second = 1; break;
        case 6: first = 1, second = 0; break;
        case 7: first = second = 0; break;
        case 8: first = second = 1; break;
        }
        for (int k = 0; k < 2; k++) {
            int ch = k ? second : first, in = 2 * pair + 1 + k;
            if (ch < 0)
                continue;
            if (in <= 4)
                share[ch] += 0.25;
            else if (elec[ch] < 0)
                elec[ch] = in; /* a pair on one channel: named by its odd input */
        }
        if (pair == 2 && v == 7)
            pair56 = (g[0x21] >> 2) & 1;
    }

    int colour = col[GREEN] > 0 ? GREEN : col[RED] > 0 ? RED : IR;
    bool optical = share[0] + share[1] > 0;
    bool isfloat = optical && mod_type == 1;
    if (optical) {
        int one_colour = (col[GREEN] > 0) + (col[RED] > 0) + (col[IR] > 0);
        bool ok = one_colour == 1 && lit_drivers == 2 && elec[0] < 0 && elec[1] < 0 && vc1 == 2 && !(g[0x21] & 3) &&
                  !(q[0] & 0x0C00);
        if (isfloat) { /* p.32-34, Table 20 */
            ok = ok && path == 0x0E6 && precon == 4 && vref == 2 && num_int == 1 && repeat % 4 == 0 &&
                 (q[0x0A] & 0x0200) && (q[0x0A] & 0x2000) && integ_w == mod_w + 1 &&
                 fabs(integ_os - (mod_off - integ_w - 0.25)) < 1e-6 && led_off >= 16 && led_off + led_w <= mod_off &&
                 mod_off == min_period - mod_w /* first float = every later float */ && mod_w >= 1;
            c.float_slots++;
        } else {
            ok = ok && path == 0x0DA && mod_type == 0 && precon == 5 && integ_w == led_w + 1 && led_off >= 16 &&
                 (q[0x0D] & 0xFF) == 0xAA && !(q[0x0D] >> 8);
            c.cont_slots++;
        }
        if (!ok)
            c.bad_optics++;
        if (s != 1)
            memcpy(c.ma, col, sizeof c.ma);
    } else {
        CHECK(total == 0, "an LED is lit in an electrical slot: %.0f mA", total);
    }

    double pos[2] = {0}, neg[2] = {0};
    double pair_v = c.dc + c.uv * 1e-6 * sin(2 * M_PI * c.freq * c.t);
    for (int p = 0; p < pulses; p++) {
        int k = p % 4;
        for (int ch = 0; ch < 2; ch++) {
            static const double GAIN[8] = {200, 100, 50, 25, 12.5, 0, 0, 0}; /* kOhm, p.92 */
            double gain = GAIN[q[4] >> (3 * ch) & 7], x = 0;              /* x: counts above 8192 */
            double per_count = gain ? 0.92e-3 * 200 / gain : 1; /* pC; 7.6 pC fill 8192 counts at 200 k (p.34) */
            if (optical) {
                double photo = c.ctr[colour] * total * share[ch]; /* uA */
                if (isfloat) {
                    bool led = !(q[0x0D] >> (12 + k) & 1);
                    double q_pc = (led ? photo * led_w * us : 0) + c.ambient * share[ch] * (min_period - mod_w) * us;
                    x = q_pc / per_count;
                } else { /* ambient is removed by the band-pass; the integrator start must sit at the zero crossing */
                    double fit = fmax(0, 1 - fabs(integ_os - 16.625) / 6);
                    x = photo * led_w * us * fit / per_count;
                }
            } else if (elec[ch] == 5 && pair56 && path == 0x0E6 && !precon && mod_type == 1 && ch == 0) { /* p.44 */
                double rin = (q[0] >> 10 & 3) ? 6500 : 500, f = 1 - exp(-mod_w * us * 1e-6 / (2 * rin * 470e-12));
                x = pair_v * f * 470e-12 / (per_count * 1e-12);
                pair_v *= 1 - f;
            } else if (elec[ch] >= 7 && (q[3] >> 10 & 3) == 2) { /* p.47: VC2 pulses, skin couples it to IN7 / IN8 */
                x = c.touched[elec[ch] - 7] ? 420 : 12;
            }
            bool rev = q[0x0D] >> k & 1, sub = q[0x0D] >> (4 + k) & 1;
            double v = floor(8192 + (rev ? -x : x));
            v = v < 0 ? 0 : v > 16383 ? 16383 : v;
            *(sub ? &neg[ch] : &pos[ch]) += v;
        }
    }
    bool sums = !(q[0] & 0x8000) && every > 1, last = (c.round + 1) % every == 0;
    for (int ch = 0; ch < (q[0] & 0x4000 ? 2 : 1); ch++) {
        uint32_t v = pos[ch] > neg[ch] ? (uint32_t)(pos[ch] - neg[ch]) : 0; /* p.19-20 */
        uint32_t dk = (uint32_t)neg[ch];
        if (sums) { /* decimation, p.20: block sum, not divided; the registers change when the sum is complete */
            CHECK((q[0x12] & 15) == 0, "the model knows the block sum only");
            v = c.sum[s][ch] += v, dk = c.dsum[s][ch] += dk;
            if (!last)
                continue;
            c.sum[s][ch] = c.dsum[s][ch] = 0;
        }
        if (!(g[0x2E] >> s & 1)) {
            g[0x30 + 8 * s + 2 * ch] = v & 0xFFFF;
            g[0x31 + 8 * s + 2 * ch] = v >> 16;
            g[0x34 + 8 * s + 2 * ch] = dk & 0xFFFF;
            g[0x35 + 8 * s + 2 * ch] = dk >> 16;
        }
        int size = q[0x10] & 7;
        if (size) {
            CHECK(size == 3, "the model knows 3-byte samples only");
            if (c.n > 512 - size) {
                c.over = 1;
                continue;
            }
            c.fifo[c.n++] = v >> 8, c.fifo[c.n++] = v, c.fifo[c.n++] = v >> 16; /* p.21 */
        }
    }
    if (!sums || last)
        g[0x01] |= 1 << s;
}

static void advance(double dt) {
    double end = c.t + dt;
    while (c.next <= end) {
        c.t = c.next;
        CHECK((c.r[0x0F] & 6) == 6, "the 1 MHz clock must be on");
        for (int s = 0; s <= (c.r[0x10] >> 8 & 15); s++)
            slot(s);
        int_line();
        c.round++;
        c.next += ((uint32_t)c.r[0x0E] << 16 | c.r[0x0D]) / c.lf;
    }
    c.t = end;
}

static void reg_write(unsigned a, uint16_t v) {
    if (c.stuck)
        return;
    bool live = a == 0x00 || a == 0x01 || a == 0x10 || a == 0x2E;
    if ((c.r[0x10] & 1) && !live)
        c.late_writes++; /* p.24 */
    if (a == 0x0F && (v & 0x8000)) {
        power_up();
        c.resets++;
    } else if (a == 0x00) {
        if (v & 0x8000)
            c.n = c.over = 0;
    } else if (a == 0x01) {
        c.r[1] &= (uint16_t)~v;
    } else if (a == 0x0A) {
        c.r[a] = (v & 0x8000) && (c.r[0x0B] & 0x400) ? (uint16_t)(trim32() / c.lf * 128) : v;
    } else if (a == 0x10) {
        if ((v & 1) && !(c.r[a] & 1))
            c.next = c.t + 200e-6, c.round = 0, memset(c.sum, 0, sizeof c.sum), memset(c.dsum, 0, sizeof c.dsum);
        if (!(v & 1))
            c.next = 1e9;
        c.r[a] = v;
    } else
        c.r[a] = v;
    int_line();
}
/* p.26-27: first address byte bit 7 = 0: 7-bit address in one byte; 1: 15-bit address in two bytes */
static int decode(const uint8_t *b, size_t n, unsigned *a) {
    if (!n)
        return 0;
    if (!(b[0] & 0x80)) {
        *a = b[0];
        return 1;
    }
    if (n < 2)
        return 0;
    *a = (unsigned)(b[0] & 0x7F) << 8 | b[1];
    return 2;
}
static bool bus_fails(void) {
    if (c.fail_after > 0 && !--c.fail_after)
        return true;
    return c.bus_dead;
}
static int bus_write(void *x, const uint8_t *b, size_t n) {
    (void)x;
    if (bus_fails())
        return -1;
    advance((n + 1) * 9 / 400e3);
    unsigned a = 0;
    int k = decode(b, n, &a);
    if (!k || (n - k) % 2 || n == (size_t)k || a >= REGS) {
        c.bad_frames++;
        return 0;
    }
    for (size_t i = k; i < n; i += 2, a++)
        reg_write(a, (uint16_t)(b[i] << 8 | b[i + 1]));
    return 0;
}
static int bus_write_read(void *x, const uint8_t *w, size_t wn, uint8_t *rx, size_t n) {
    (void)x;
    if (bus_fails())
        return -1;
    advance((wn + n + 2) * 9 / 400e3);
    unsigned a = 0;
    int k = decode(w, wn, &a);
    memset(rx, 0, n);
    if (!k || (size_t)k != wn || a >= REGS || (a != 0x2F && n % 2)) {
        c.bad_frames++;
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        if (a == 0x2F) { /* the address does not move on at the FIFO */
            rx[i] = c.n ? c.fifo[0] : 0xFF;
            if (c.n)
                memmove(c.fifo, c.fifo + 1, --c.n);
            continue;
        }
        unsigned reg = a + i / 2;
        uint16_t v = reg == 0 ? (uint16_t)(c.over << 13 | c.n) : c.r[reg];
        if (reg >= 0x30 && reg < 0x90)
            c.r[0x01] &= (uint16_t)~(1 << (reg - 0x30) / 8); /* INT_ACLEAR: reading data clears its flag (p.76) */
        rx[i] = i & 1 ? v & 0xFF : v >> 8;
    }
    int_line();
    return 0;
}
static void nap(void *x, int ms) {
    (void)x;
    advance(ms * 1e-3);
}
static uint32_t pulse(void *x) { /* a pulse on GPIO1: p.86 (pin 1 = input), p.88 (TIMESTAMP_GPIO = GPIO1) */
    (void)x;
    advance(3e-6);
    if (!c.no_pulse && (c.r[0x0C] & 0x8000) && (c.r[0x22] >> 3 & 7) == 1 && (c.r[0x26] >> 4 & 3) == 1 && (c.r[0x0B] & 0x400)) {
        uint32_t k = (uint32_t)((c.t - c.stamp) * c.lf);
        c.stamp = c.t;
        c.r[0x11] = k, c.r[0x12] = k >> 16, c.r[0x0C] &= 0x7FFF;
    }
    return (uint32_t)llround(c.t * 1e6);
}

static void world(double green) { /* a fresh chip and our board on skin with this green transfer ratio (uA/mA) */
    memset(&c, 0, sizeof c);
    c.ctr[GREEN] = green, c.ctr[RED] = green * 2, c.ctr[IR] = green * 3;
    c.freq = 10;
    c.min_rest = 1;
    c.lit_at = -1;
    c.lf = 1e6;
    c.hf = 32e6;
    power_up();
}
