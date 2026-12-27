/* SPDX-License-Identifier: Apache-2.0 */
#include "npm1300.h"
#include <math.h>

/* MAIN (p.123-143) */
enum { EVENTSVBUSIN0SET = 0x16, EVENTSVBUSIN0CLR = 0x17, INTENVBUSIN0SET = 0x18 };
/* VBUSIN (p.24-26) */
enum { TASKUPDATEILIM = 0x00, VBUSINILIM0 = 0x01, VBUSINSTATUS = 0x07 };
/* BCHARGER (p.36-46) */
enum { TASKRELEASEERR = 0x00, TASKCLEARCHGERR = 0x01, ENABLESET = 0x04, ENABLECLR = 0x05, DISABLECLR = 0x07,
       ISETMSB = 0x08, ISETLSB = 0x09, VTERM = 0x0C, VTERMR = 0x0D, VTRICKLESEL = 0x0E, ITERMSEL = 0x0F,
       NTCCOLD = 0x10, DIETEMPSTOP = 0x18, CHARGESTATUS = 0x34, ERRREASON = 0x36, CONFIG = 0x3C };
/* ADC (p.101-108) */
enum { TASKVBAT = 0x00, TASKNTC = 0x01, ADCNTCRSEL = 0x0A, IBATSTATUS = 0x10, IBATMEASEN = 0x24 };
/* GPIOS (p.87-95), LDSW (p.76-79), LEDDRV (p.82-84), SHIP (p.118-120) */
enum { GPIOMODE1 = 0x01, GPIOPDEN1 = 0x10 };
enum { LDSW1SET = 0x00, LDSWSTATUS = 0x04, LDSW1GPISEL = 0x05, LDSWCONFIG = 0x07, LDSW1LDOSEL = 0x08 };
enum { LEDMODE0 = 0x00, LEDSET0 = 0x03 };
enum { SHPHLDSTROBE = 0x01, ENTERSHIP = 0x02, SHPHLDCONFIG = 0x04 };

/* die temperature limit for charging, on skin: stop 90 degC, resume 80 degC (code = (394.67 - T) / 0.7926, p.31) */
#define DIE_STOP 384
#define DIE_RESUME 397
#define VBUS_SEEN 0x25 /* VBUSINSTATUS: present, over-voltage, VBUSOUT active (p.26) */

static int wr(npm1300_t *d, uint8_t bank, uint8_t off, uint8_t v)
{
    uint8_t b[3] = {bank, off, v};
    return d->bus.write(d->bus.ctx, b, 3) ? DRV_BUS : DRV_OK;
}
static int rdn(npm1300_t *d, uint8_t bank, uint8_t off, uint8_t *v, size_t n)
{
    uint8_t a[2] = {bank, off};
    return d->bus.write_read(d->bus.ctx, a, 2, v, n) ? DRV_BUS : DRV_OK;
}
static int rd(npm1300_t *d, uint8_t bank, uint8_t off, uint8_t *v) { return rdn(d, bank, off, v, 1); }
static int set(npm1300_t *d, uint8_t bank, uint8_t off, uint8_t v)
{
    uint8_t back;
    DRV_TRY(wr(d, bank, off, v));
    DRV_TRY(rd(d, bank, off, &back));
    return back == v ? DRV_OK : DRV_NOT_SET;
}

static uint8_t vterm_code(uint16_t mv) { return (uint8_t)(4 + (mv - 4000) / 50); } /* p.40: 4.00 V = 4 */

typedef struct {
    uint8_t bank, off, val;
} reg_t;
#define N_SETTINGS 30
static void settings(const npm1300_t *d, reg_t t[N_SETTINGS])
{
    const npm1300_charge_t *c = &d->chg;
    int i = 0;
#define S(b, o, v) t[i++] = (reg_t){b, o, (uint8_t)(v)}
    S(NPM_GPIO, GPIOPDEN1, 0);                 /* GPIO1 is an output: no pull */
    S(NPM_GPIO, GPIOMODE1, 5);                 /* interrupt output (p.88) */
    S(NPM_ADC, ADCNTCRSEL, 1);                 /* 10 kohm (p.104) */
    S(NPM_BCHG, ISETMSB, c->charge_ma / 4);    /* p.29 Table 11: 32 mA = 8/0, 34 mA = 8/1 */
    S(NPM_BCHG, ISETLSB, c->charge_ma % 4 / 2);
    S(NPM_BCHG, VTERM, vterm_code(c->vterm_mv));
    S(NPM_BCHG, VTERMR, vterm_code(c->vterm_warm_mv));
    S(NPM_BCHG, VTRICKLESEL, 0);               /* 2.9 V */
    S(NPM_BCHG, ITERMSEL, 0);                  /* 10 % */
    const uint16_t ntc[4] = {c->ntc_cold, c->ntc_cool, c->ntc_warm, c->ntc_hot};
    for (int k = 0; k < 4; k++) {              /* MSB register, then two LSBs (p.41-43) */
        S(NPM_BCHG, NTCCOLD + 2 * k, ntc[k] >> 2);
        S(NPM_BCHG, NTCCOLD + 2 * k + 1, ntc[k] & 3);
    }
    S(NPM_BCHG, DIETEMPSTOP, DIE_STOP >> 2);
    S(NPM_BCHG, DIETEMPSTOP + 1, DIE_STOP & 3);
    S(NPM_BCHG, DIETEMPSTOP + 2, DIE_RESUME >> 2);
    S(NPM_BCHG, DIETEMPSTOP + 3, DIE_RESUME & 3);
    S(NPM_BCHG, CONFIG, 0);
    S(NPM_LDSW, LDSW1LDOSEL, 0);               /* both are switches, not LDOs (p.79) */
    S(NPM_LDSW, LDSW1LDOSEL + 1, 0);
    S(NPM_LDSW, LDSW1GPISEL, 0);
    S(NPM_LDSW, LDSW1GPISEL + 1, 0);
    S(NPM_LDSW, LDSWCONFIG, 0xC0);             /* soft start 10 mA, discharge both outputs when off (p.78) */
    S(NPM_LEDDRV, LEDMODE0, 0);                /* red: charger error (p.82) */
    S(NPM_LEDDRV, LEDMODE0 + 1, 1);            /* green: charging */
    S(NPM_LEDDRV, LEDMODE0 + 2, 2);            /* blue: ours */
#undef S
    while (i < N_SETTINGS)
        t[i++] = (reg_t){NPM_ADC, ADCNTCRSEL, 1};
}

int npm1300_irq_setup(npm1300_t *d)
{
    DRV_TRY(set(d, NPM_GPIO, GPIOPDEN1, 0));
    DRV_TRY(set(d, NPM_GPIO, GPIOMODE1, 5));                    /* interrupt output (p.88) */
    DRV_TRY(wr(d, NPM_MAIN, EVENTSVBUSIN0CLR, 0x3F));
    return wr(d, NPM_MAIN, INTENVBUSIN0SET, 0x03);              /* detected, removed (p.138) */
}

int npm1300_vbus_limit(npm1300_t *d)
{
    DRV_TRY(set(d, NPM_VBUSIN, VBUSINILIM0, d->chg.vbus_ma >= 500 ? 5 : 1)); /* p.24 */
    return wr(d, NPM_VBUSIN, TASKUPDATEILIM, 1);
}

int npm1300_configure(npm1300_t *d)
{
    reg_t t[N_SETTINGS];
    settings(d, t);
    DRV_TRY(wr(d, NPM_BCHG, ENABLECLR, 1)); /* current may change only with the charger off (p.28) */
    for (int i = 0; i < N_SETTINGS; i++)
        DRV_TRY(set(d, t[i].bank, t[i].off, t[i].val));
    DRV_TRY(npm1300_vbus_limit(d));
    DRV_TRY(wr(d, NPM_ADC, IBATMEASEN, 1));
    DRV_TRY(wr(d, NPM_BCHG, TASKCLEARCHGERR, 1));
    DRV_TRY(wr(d, NPM_BCHG, TASKRELEASEERR, 1));
    DRV_TRY(wr(d, NPM_BCHG, DISABLECLR, 3)); /* recharge allowed, NTC limits obeyed (p.39) */
    return wr(d, NPM_BCHG, ENABLESET, 1);
}

int npm1300_check(npm1300_t *d)
{
    reg_t t[N_SETTINGS];
    settings(d, t);
    for (int i = 0; i < N_SETTINGS; i++) {
        uint8_t v;
        DRV_TRY(rd(d, t[i].bank, t[i].off, &v));
        if (v != t[i].val)
            return DRV_NOT_SET;
    }
    return DRV_OK;
}

int npm1300_events(npm1300_t *d, uint8_t *ev)
{
    DRV_TRY(rd(d, NPM_MAIN, EVENTSVBUSIN0SET, ev));
    return *ev ? wr(d, NPM_MAIN, EVENTSVBUSIN0CLR, *ev) : DRV_OK; /* clear only what was seen */
}

int npm1300_vbus(npm1300_t *d, bool *present)
{
    uint8_t v;
    DRV_TRY(rd(d, NPM_VBUSIN, VBUSINSTATUS, &v));
    *present = v & VBUS_SEEN;
    return DRV_OK;
}

int npm1300_loadsw(npm1300_t *d, int sw, bool on)
{
    return wr(d, NPM_LDSW, (uint8_t)(LDSW1SET + 2 * (sw - 1) + !on), 1); /* p.76 */
}

int npm1300_loadsw_status(npm1300_t *d, bool *sw1, bool *sw2)
{
    uint8_t v;
    DRV_TRY(rd(d, NPM_LDSW, LDSWSTATUS, &v));
    *sw1 = v & 0x01;
    *sw2 = v & 0x04; /* p.77 */
    return DRV_OK;
}

int npm1300_led(npm1300_t *d, int led, bool on) { return wr(d, NPM_LEDDRV, (uint8_t)(LEDSET0 + 2 * led + !on), 1); }

int npm1300_measure_start(npm1300_t *d)
{
    DRV_TRY(wr(d, NPM_ADC, TASKVBAT, 1));
    return wr(d, NPM_ADC, TASKNTC, 1);
}

int npm1300_measure_read(npm1300_t *d, npm1300_batt_t *b)
{
    uint8_t r[11]; /* 0x10..0x1A (p.105-108) */
    DRV_TRY(rdn(d, NPM_ADC, IBATSTATUS, r, sizeof r));
    DRV_TRY(rd(d, NPM_BCHG, CHARGESTATUS, &b->status));
    DRV_TRY(rd(d, NPM_BCHG, ERRREASON, &b->error));
    unsigned vbat = (unsigned)r[1] << 2 | (r[5] & 3), ntc = (unsigned)r[2] << 2 | (r[5] >> 2 & 3);
    unsigned ibat = (unsigned)r[8] << 2 | (r[10] >> 4 & 3);
    b->vbat_mv = (uint16_t)(vbat * 5000u / 1023u); /* p.99, full scale 5 V (p.101) */
    b->batt_c10 = INT16_MIN;
    if (ntc > 0 && ntc < 1023) { /* p.100 */
        float k = 1.0f / (1.0f / 298.15f - logf(1024.0f / (float)ntc - 1.0f) / (float)d->chg.ntc_beta);
        b->batt_c10 = (int16_t)lroundf((k - 273.15f) * 10.0f);
    }
    /* full scale (p.100): charging = charge setting x 1.25; discharging = the 1 A limit (reset value) x 0.836 */
    int mode = r[0] >> 2 & 3;
    float fs = mode == 3 ? d->chg.charge_ma * 1.25f : mode == 1 ? -836.0f : 0.0f;
    b->ibat_ok = !(r[0] & 0x10) && fs != 0.0f;
    b->ibat_ma = b->ibat_ok ? (int16_t)lroundf((float)ibat / 1023.0f * fs) : 0;
    return DRV_OK;
}

int npm1300_ship(npm1300_t *d)
{
    bool vbus;
    DRV_TRY(npm1300_vbus(d, &vbus));
    if (vbus)
        return DRV_NOT_SET; /* with VBUS the chip would not stay off (p.117) */
    DRV_TRY(set(d, NPM_SHIP, SHPHLDCONFIG, 3)); /* wake: button held 96 ms */
    DRV_TRY(wr(d, NPM_SHIP, SHPHLDSTROBE, 1));
    return wr(d, NPM_SHIP, ENTERSHIP, 1);
}

int npm1300_percent(uint16_t vbat_mv, int ibat_ma)
{
    /* A generic resting-voltage curve for a 4.2 V Li-polymer cell, NOT measured on ours. 0.3 ohm for cell and
     * protection board is a guess (cell <= 0.19 ohm AC). Expect +-15 to 20 points, worse in the flat middle. */
    static const struct {
        uint16_t mv;
        uint8_t pct;
    } T[] = {{3300, 0}, {3500, 3}, {3680, 10}, {3730, 20}, {3770, 30}, {3790, 40}, {3820, 50}, {3870, 60},
             {3920, 70}, {3980, 80}, {4080, 90}, {4180, 100}};
    int v = vbat_mv - ibat_ma * 3 / 10;
    const int n = sizeof T / sizeof *T;
    if (v <= T[0].mv)
        return 0;
    if (v >= T[n - 1].mv)
        return 100;
    int i = 1;
    while (v > T[i].mv)
        i++;
    return T[i - 1].pct + (v - T[i - 1].mv) * (T[i].pct - T[i - 1].pct) / (T[i].mv - T[i - 1].mv);
}
