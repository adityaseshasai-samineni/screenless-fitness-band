/* SPDX-License-Identifier: Apache-2.0
 * Register-level models of the BMI270, TMP117 and nPM1300, written from the datasheets ("p.N" = PDF page) with their
 * own literal addresses and values, not from the drivers' constants. One shared clock; one bus. */
#include "bus.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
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

static uint64_t us_now; /* the only clock */

/* the bus: every chip can be dead, lose one transfer, and the test can act between transfers */
typedef struct {
    bool dead;
    int fail_at; /* the n-th transfer from now fails, once; 0 = none */
} fault_t;
static long transfers;
static void (*on_transfer)(long n); /* called before and after each PMIC transfer (n, then -n) */
static bool lose(fault_t *f)
{
    if (f->fail_at && !--f->fail_at)
        return true;
    return f->dead;
}
static void chip_sleep(void *x, uint32_t us)
{
    (void)x;
    us_now += us;
}

/* ------------------------------------------------------------------ BMI270 (bst-bmi270-ds000) */
typedef struct {
    fault_t f;
    uint8_t r[128], cfg[8192], fifo[2048];
    const uint8_t *good_cfg;
    size_t good_len;
    int fifo_n, violations, overread;
    uint8_t id;
    bool init_done, mute; /* mute: stops producing samples */
    uint64_t last_write, ready_at, next_sample;
    float g[3]; /* acceleration in the CHIP's axes */
} bmi_t;
static bmi_t bm;

static void bmi_reset(void) /* register map, p.56-121 */
{
    memset(bm.r, 0, sizeof bm.r);
    bm.r[0x40] = 0xA8;
    bm.r[0x41] = 0x02;
    bm.r[0x45] = 0x88;
    bm.r[0x48] = 0x02;
    bm.r[0x49] = 0x10;
    bm.r[0x7C] = 0x03;
    bm.fifo_n = 0;
    bm.init_done = false;
    bm.ready_at = 0;
}
static void bmi_world(void) /* samples appear at the output data rate */
{
    int odr = bm.r[0x40] & 15;
    if (!(bm.r[0x7D] & 4) || bm.mute || odr < 5 || odr > 12) {
        bm.next_sample = us_now;
        return;
    }
    double period = 1e6 / (25.0 * pow(2, odr - 6));
    for (; bm.next_sample + (uint64_t)period <= us_now; bm.next_sample += (uint64_t)period) {
        if (!(bm.r[0x49] & 0x40) || (bm.r[0x49] & 0x10)) /* accelerometer in the FIFO, headerless */
            continue;
        double range = 2 << (bm.r[0x41] & 3); /* g full scale */
        uint8_t fr[6];
        for (int k = 0; k < 3; k++) {
            double v = bm.g[k] / range * 32768.0;
            v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
            int16_t c = (int16_t)lround(v);
            fr[2 * k] = (uint8_t)c;
            fr[2 * k + 1] = (uint8_t)((uint16_t)c >> 8);
        }
        if (bm.fifo_n + 6 > (int)sizeof bm.fifo) { /* stop_on_full = 0: the oldest goes */
            memmove(bm.fifo, bm.fifo + 6, (size_t)bm.fifo_n - 6);
            bm.fifo_n -= 6;
        }
        memcpy(bm.fifo + bm.fifo_n, fr, 6);
        bm.fifo_n += 6;
    }
}
static int bmi_write(void *x, const uint8_t *b, size_t n)
{
    (void)x;
    transfers++;
    us_now += 100;
    if (lose(&bm.f))
        return -1;
    bmi_world();
    uint8_t reg = b[0];
    if ((bm.r[0x7C] & 1) && bm.last_write && us_now - bm.last_write < 450)
        bm.violations++; /* p.26: 450 us between writes in advanced power save */
    bm.last_write = us_now;
    if (reg == 0x5E) { /* INIT_DATA: a burst into the configuration memory at INIT_ADDR words */
        size_t at = (size_t)((bm.r[0x5B] & 15) | bm.r[0x5C] << 4) * 2;
        if ((bm.r[0x7C] & 1) || bm.r[0x59] || (n - 1) % 2 || at + n - 1 > sizeof bm.cfg)
            bm.violations++;
        else
            memcpy(bm.cfg + at, b + 1, n - 1);
        return 0;
    }
    for (size_t i = 1; i < n; i++, reg++) {
        uint8_t v = b[i];
        if (reg == 0x7E) {
            if (v == 0xB6)
                bmi_reset();
            else if (v == 0xB0)
                bm.fifo_n = 0;
            else
                bm.violations++;
            continue;
        }
        bool known = (reg >= 0x40 && reg <= 0x49) || reg == 0x53 || reg == 0x58 || reg == 0x59 || reg == 0x5B ||
                     reg == 0x5C || reg == 0x7C || reg == 0x7D;
        if (!known)
            bm.violations++;
        if (reg == 0x59 && v == 1) {
            if (bm.init_done)
                bm.violations++; /* p.20: once per reset */
            bm.init_done = true;
            bm.ready_at = us_now + 20000;
        }
        bm.r[reg & 127] = v;
    }
    return 0;
}
static int bmi_read_regs(void *x, const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
    (void)x;
    transfers++;
    us_now += 100 + 25 * rn;
    if (lose(&bm.f) || wn != 1)
        return -1;
    bmi_world();
    uint8_t reg = w[0];
    if (reg == 0x26) { /* FIFO_DATA does not auto-increment; in power save it needs p.41's conditions */
        int wtm = bm.r[0x46] | bm.r[0x47] << 8;
        if ((bm.r[0x7C] & 1) && !((bm.r[0x7C] & 2) && bm.fifo_n >= wtm && wtm && (bm.r[0x58] & 2)))
            bm.violations++;
        size_t have = rn < (size_t)bm.fifo_n ? rn : (size_t)bm.fifo_n;
        memcpy(r, bm.fifo, have);
        for (size_t i = have; i < rn; i++)
            r[i] = (i - have) & 1 ? 0x80 : 0x00; /* p.38: 0x8000 */
        bm.overread += rn > have;
        memmove(bm.fifo, bm.fifo + have, (size_t)bm.fifo_n - have);
        bm.fifo_n -= (int)have;
        return 0;
    }
    for (size_t i = 0; i < rn; i++, reg++) {
        uint8_t v = bm.r[reg & 127];
        if (reg == 0x00)
            v = bm.id;
        else if (reg == 0x21)
            v = bm.ready_at && us_now >= bm.ready_at && bm.good_cfg &&
                        !memcmp(bm.cfg, bm.good_cfg, bm.good_len) ? 1 : bm.ready_at ? 2 : 0;
        else if (reg == 0x24)
            v = (uint8_t)bm.fifo_n;
        else if (reg == 0x25)
            v = (uint8_t)(bm.fifo_n >> 8);
        r[i] = v;
    }
    return 0;
}

/* ------------------------------------------------------------------ TMP117 (SNOSD82) */
typedef struct {
    fault_t f;
    uint16_t temp, cfg, id;
    double world_c;
    uint64_t done_at, reset_until;
    bool never_ready;
    int violations, conversions;
} tmp_t;
static tmp_t tm;

static void tmp_reset(void)
{
    tm.temp = 0x8000;
    tm.cfg = 0x0220; /* p.27: factory */
    tm.done_at = 0;
}
static void tmp_world(void)
{
    if (tm.done_at && us_now >= tm.done_at && !tm.never_ready) {
        tm.temp = (uint16_t)(int16_t)lround(tm.world_c / 0.0078125);
        tm.cfg = (uint16_t)((tm.cfg & ~0x0C00) | 0x0400 | 0x2000); /* shutdown, Data_Ready */
        tm.done_at = 0;
    }
}
static int tmp_write(void *x, const uint8_t *b, size_t n)
{
    (void)x;
    transfers++;
    us_now += 100;
    if (lose(&tm.f))
        return -1;
    tmp_world();
    if (us_now < tm.reset_until)
        tm.violations++; /* a write during the reset or EEPROM load is lost */
    if (n != 3 || b[0] != 0x01) {
        tm.violations++;
        return 0;
    }
    uint16_t v = (uint16_t)(b[1] << 8 | b[2]);
    if (v & 2) {
        tmp_reset();
        tm.reset_until = us_now + 2000;
        return 0;
    }
    tm.cfg = (uint16_t)((tm.cfg & 0xE000) | (v & 0x1FFC));
    if ((v >> 10 & 3) == 3) {
        static const int AVG[4] = {1, 8, 32, 64};
        tm.done_at = us_now + 17500u * (unsigned)AVG[v >> 5 & 3]; /* p.6: worst case */
        tm.conversions++;
    }
    return 0;
}
static int tmp_read_regs(void *x, const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
    (void)x;
    transfers++;
    us_now += 150;
    if (lose(&tm.f) || wn != 1 || rn != 2)
        return -1;
    tmp_world();
    uint16_t v = w[0] == 0 ? tm.temp : w[0] == 1 ? tm.cfg : w[0] == 0x0F ? tm.id : 0;
    if (w[0] <= 1)
        tm.cfg &= ~0x2000; /* p.27: Data_Ready clears on reading either */
    r[0] = (uint8_t)(v >> 8);
    r[1] = (uint8_t)v;
    return 0;
}

/* ------------------------------------------------------------------ nPM1300 (PS v1.1) */
typedef struct {
    fault_t f;
    uint8_t r[16][256];
    bool vbus, sw1, sw2, led[3], shipped, forget; /* forget: writes are accepted but not kept */
    bool stuck_sw1;
    double vbat, ntc_c, ibat_frac; /* ibat_frac of the full scale */
    bool charging;
    int violations, adc_vbat, adc_ntc;
    uint64_t adc_at;
} npm_t;
static npm_t pm;

static void npm_reset(void) /* reset values that are not zero */
{
    memset(pm.r, 0, sizeof pm.r);
    pm.r[0x02][0x01] = 1;     /* VBUSINILIM0: 100 mA (p.24) */
    pm.r[0x03][0x0A] = 207;   /* discharge limit 1 A (p.33) */
    pm.r[0x03][0x0B] = 1;
    pm.r[0x03][0x10] = 0xBB;  /* NTC cold (p.41) */
    pm.r[0x03][0x11] = 0x01;
    pm.r[0x05][0x0A] = 1;     /* NTC 10 k (p.104) */
    pm.r[0x06][0x10] = 1;     /* GPIO1 pull-down on (p.91) */
    pm.r[0x0A][0x01] = 1;     /* LED modes 0, 1, 2 (p.82) */
    pm.r[0x0A][0x02] = 2;
    pm.sw1 = pm.sw2 = pm.shipped = false;
    memset(pm.led, 0, sizeof pm.led);
    pm.adc_at = 0;
}
static bool npm_irq_line(void)
{
    return !pm.shipped && pm.r[0x06][0x01] == 5 && (pm.r[0x00][0x16] & pm.r[0x00][0x18]);
}
static void npm_plug(bool in)
{
    if (in == pm.vbus)
        return;
    pm.vbus = in;
    pm.r[0x00][0x16] |= in ? 1 : 2;
    pm.r[0x02][0x01] = 1; /* p.21: the input limit returns to 100 mA */
}
static void npm_reg_write(uint8_t bank, uint8_t off, uint8_t v)
{
    uint8_t *q = &pm.r[bank][off];
    switch (bank) {
    case 0x00: /* events (p.138) */
        if (off == 0x17)
            pm.r[0][0x16] &= (uint8_t)~v;
        else if (off == 0x18)
            pm.r[0][0x18] |= v;
        else if (off == 0x19)
            pm.r[0][0x18] &= (uint8_t)~v;
        else
            pm.violations++;
        return;
    case 0x02:
        if (off > 0x02)
            pm.violations++;
        break;
    case 0x03:
        if (off == 0x04) {
            pm.charging = true;
            return;
        }
        if (off == 0x05) {
            pm.charging = false;
            return;
        }
        if (off <= 0x07)
            return; /* error release / clear, recharge and NTC enables */
        if ((off == 0x08 || off == 0x09) && pm.charging && !pm.forget && *q != v)
            pm.violations++; /* p.28: disable the charger first */
        if (off >= 0x34 && off <= 0x36)
            pm.violations++;
        break;
    case 0x05:
        if (off == 0x00 || off == 0x01) { /* measure VBAT / NTC (p.101) */
            if (off == 0x00)
                pm.adc_vbat = (int)lround(pm.vbat / 5.0 * 1023);
            else {
                double rt = 10e3 * exp(3380 * (1 / (273.15 + pm.ntc_c) - 1 / 298.15));
                pm.adc_ntc = (int)lround(1024 * rt / (rt + 10e3));
            }
            pm.adc_at = us_now + 250;
            return;
        }
        if (off != 0x0A && off != 0x24)
            pm.violations++;
        break;
    case 0x06:
        if (off != 0x01 && off != 0x10)
            pm.violations++;
        break;
    case 0x08: /* load switches (p.76-79) */
        if (off <= 0x03) {
            if (v & 1) {
                if (off == 0 && !pm.stuck_sw1)
                    pm.sw1 = true;
                if (off == 1)
                    pm.sw1 = false;
                if (off == 2)
                    pm.sw2 = true;
                if (off == 3)
                    pm.sw2 = false;
            }
            return;
        }
        if (off < 0x05 || off > 0x09)
            pm.violations++;
        break;
    case 0x0A:
        if (off >= 0x03 && off <= 0x08) {
            if (v & 1)
                pm.led[(off - 3) / 2] = !((off - 3) & 1);
            return;
        }
        if (off > 0x02)
            pm.violations++;
        break;
    case 0x0B:
        if (off == 0x02 && v & 1) {
            if (pm.vbus)
                pm.violations++; /* p.117 */
            if (pm.r[0x0B][0x10])
                pm.shipped = true; /* the strobe came first */
            else
                pm.violations++;
            return;
        }
        if (off == 0x01) {
            pm.r[0x0B][0x10] = v & 1;
            return;
        }
        if (off != 0x04)
            pm.violations++;
        break;
    default:
        pm.violations++;
        return;
    }
    if (!pm.forget)
        *q = v;
}
static int npm_write(void *x, const uint8_t *b, size_t n)
{
    (void)x;
    long k = ++transfers;
    us_now += 100;
    if (on_transfer)
        on_transfer(k);
    int e = lose(&pm.f) || pm.shipped || n != 3 || b[0] > 0x0F ? -1 : 0;
    if (!e)
        npm_reg_write(b[0], b[1], b[2]);
    if (on_transfer)
        on_transfer(-k);
    return e;
}
static int npm_read_regs(void *x, const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
    (void)x;
    long k = ++transfers;
    us_now += 120 + 25 * rn;
    if (on_transfer)
        on_transfer(k);
    int e = lose(&pm.f) || pm.shipped || wn != 2 || w[0] > 0x0F ? -1 : 0;
    for (size_t i = 0; !e && i < rn; i++) {
        uint8_t bank = w[0], off = (uint8_t)(w[1] + i), v = pm.r[bank][off];
        if (bank == 0x02 && off == 0x07)
            v = pm.vbus ? 0x01 | 0x20 : 0; /* present, VBUSOUT (p.26) */
        if (bank == 0x08 && off == 0x04)
            v = (uint8_t)((pm.sw1 ? 0x01 : 0) | (pm.sw2 ? 0x04 : 0));
        if (bank == 0x03 && off == 0x34)
            v = (uint8_t)(0x01 | (pm.vbus && pm.charging ? 0x08 : 0));
        if (bank == 0x05 && off >= 0x10 && off <= 0x1A) { /* results (p.105-108) */
            int ib = (int)lround(fabs(pm.ibat_frac) * 1023);
            if (pm.adc_at && us_now < pm.adc_at)
                pm.violations++;
            v = off == 0x10 ? (uint8_t)((pm.vbus && pm.charging ? 3 : 1) << 2)
                : off == 0x11 ? (uint8_t)(pm.adc_vbat >> 2)
                : off == 0x12 ? (uint8_t)(pm.adc_ntc >> 2)
                : off == 0x15 ? (uint8_t)((pm.adc_vbat & 3) | (pm.adc_ntc & 3) << 2)
                : off == 0x18 ? (uint8_t)(ib >> 2)
                : off == 0x1A ? (uint8_t)((ib & 3) << 4) : 0;
        }
        r[i] = v;
    }
    if (on_transfer)
        on_transfer(-k);
    return e;
}

static void chips_power_up(void)
{
    static const uint8_t *cfg;
    static size_t len;
    if (bm.good_cfg)
        cfg = bm.good_cfg, len = bm.good_len;
    memset(&bm, 0, sizeof bm);
    memset(&tm, 0, sizeof tm);
    memset(&pm, 0, sizeof pm);
    bm.good_cfg = cfg;
    bm.good_len = len;
    bm.id = 0x24; /* p.58 */
    bmi_reset();
    bm.g[2] = -1; /* face down on the board: see DRIVER_STATUS.md */
    tm.id = 0x0117;
    tm.world_c = 33.20;
    tmp_reset();
    npm_reset();
    pm.vbat = 3.9;
    pm.ntc_c = 25;
    pm.ibat_frac = 0.01;
    on_transfer = NULL;
}
static const band_bus_t BMI_BUS = {bmi_write, bmi_read_regs, chip_sleep, NULL};
static const band_bus_t TMP_BUS = {tmp_write, tmp_read_regs, chip_sleep, NULL};
static const band_bus_t NPM_BUS = {npm_write, npm_read_regs, chip_sleep, NULL};
