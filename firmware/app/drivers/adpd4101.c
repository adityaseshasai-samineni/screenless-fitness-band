/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0 (firmware/drivers/adpd4100.c).
 * CHANGED for the DIY Band firmware (2026-12): see adpd4101.h and lib/loop0/NOTICE.md.
 *
 * Our wiring (band-hw/DESIGN.md): photodiodes on IN1..IN4 with their cathodes on VC1; ECG on IN5 (E1) and
 * IN6 (E2); lead-off on IN7 (E1) and IN8 (E2); stimulus VC2 (E3). LED1A/LED2A green, LED1B/LED2B red,
 * LED3A/LED4A infrared, LED3B/LED4B not connected. */
#include "adpd4101.h"
#include <math.h>
#include <string.h>

enum { FIFO_STATUS = 0x00, INT_DATA = 0x01, CHIP_ID = 0x08, OSC32M, OSC32M_CAL, OSC1M, OSC32K, TS_FREQ, TS_FREQH, SYS_CTL,
       OPMODE, STAMP_L, INT_ENABLE_XD = 0x14, INPUT_SLEEP = 0x20, INPUT_CFG, GPIO_CFG, GPIO01, GPIO_EXT = 0x26, DATA_HOLD = 0x2E,
       FIFO_DATA, SIGNAL_A,
       /* time slot A; the others follow every 0x20 (p.89) */
       TS_CTRL = 0x100, TS_PATH, INPUTS, CATHODE, AFE_TRIM, LED_12, LED_34, COUNTS, PERIOD, LED_PULSE, INTEG_SETUP, INTEG_OS,
       MOD_PULSE, PATTERN, ADC_OFF1, ADC_OFF2, DATA_FORMAT, LIT_FORMAT, DECIMATE };
#define SLOT(n) ((n) * 0x20)
#define B_SIDE 0x80                   /* LED_DRIVESIDE: output B of a driver (p.96) */
#define SUBSAMPLE 0x8000              /* TS_CTRL: run once every DECIMATE + 1 rounds (p.89) */
#define CH2_EN 0x4000
#define SLOW ((ADPD_ECG_HZ / ADPD_PPG_HZ - 1) << 4) /* DECIMATE bits 10:4: 256 / 32 = 8 (p.93) */
#define GPIO_RUN 0x0002               /* GPIO0 = output, GPIO1..3 off (p.86) */
#define GPIO0_INTX 0x0002             /* GPIOOUT0 = Interrupt X (p.87) */
#define FS_PULSE 8192.0f              /* counts one pulse can add above the 8192 offset of the 14-bit ADC */
typedef struct {
    uint16_t reg, val;
} rv_t;
static const rv_t common[] = {
    {SYS_CTL, 0x0006},     /* the chip's own 1 MHz clock */
    {INPUT_SLEEP, 0x0022}, /* p.71: IN1..IN4 to VC1 between samples, the four electrode inputs float */
    {INPUT_CFG, 0x0004},   /* p.72: IN5 and IN6 form one differential pair */
};
static const rv_t ppg[] = { /* continuous connect mode, p.28-31 Table 18 */
    {TS_PATH, 0x40DA},     /* 8 us settling, then TIA, band-pass, integrator, ADC */
    {INPUTS, 0x0055},      /* p.90-91: IN1 and IN3 to channel 1, IN2 and IN4 to channel 2 */
    {CATHODE, 0x5002},     /* anode to TIA_VREF, VC1 = TIA_VREF + 215 mV. VC2 stays put: nothing reaches the skin */
    {COUNTS, 0x0100 | ADPD_PULSES},
    {PERIOD, 0x0000},
    {MOD_PULSE, 0x0001},   /* its reset value: float mode leaves it set */
    {LED_PULSE, 0x0210},   /* 2 us of light, 16 us after the preconditioning */
    {INTEG_SETUP, 0x0003}, /* 3 us of integration */
    {PATTERN, 0x00AA},     /* integrator chopping */
    {ADC_OFF1, 0}, {ADC_OFF2, 0},
    {DATA_FORMAT, 0x0000}, /* read from its registers, not the buffer */
    {LIT_FORMAT, 0x0000},
};
/* float LED mode, p.32-34. MOD_OFFSET - INTEG_WIDTH - 250 ns in the units of INTEG_OFFSET (whole us above bit 5,
 * 31.25 ns steps below, p.95): with the 32 us pulse, 50 - 3 - 0.25 = 46 us + 24 steps */
#define F_WIDTH (ADPD_FLOAT_MOD_WIDTH + 1)
#define F_INTEG ((uint16_t)(((ADPD_FLOAT_MOD_OFFSET - F_WIDTH - 1) << 5) | 24))
static const rv_t fl[] = {
    {TS_PATH, 0x40E6},     /* p.33: 8 us precondition; TIA, integrator, ADC (no band-pass) */
    {INPUTS, 0x0055},
    {CATHODE, 0x4002},     /* PRECON = 4: anode to the TIA input; VC1 = TIA_VREF + 215 mV; VC2 as in the PPG slot */
    {COUNTS, 0x0100 | ADPD_FLOAT_REPEATS},
    {PERIOD, 0x1000 | ADPD_FLOAT_MIN_PERIOD}, /* MOD_TYPE = 1: connect only during the pulse */
    {LED_PULSE, (ADPD_FLOAT_LED_WIDTH << 8) | ADPD_FLOAT_LED_OFFSET},
    {INTEG_SETUP, 0x2200 | F_WIDTH},          /* band-pass of both channels powered down */
    {INTEG_OS, F_INTEG},
    {MOD_PULSE, (ADPD_FLOAT_MOD_WIDTH << 8) | ADPD_FLOAT_MOD_OFFSET},
    {PATTERN, 0x9090},     /* pulses 1 and 4 of each group: LED off and subtracted */
    {ADC_OFF1, 0}, {ADC_OFF2, 0}, {DATA_FORMAT, 0}, {LIT_FORMAT, 0},
};
static const rv_t ecg[] = { /* sleep float ECG, time slot A, p.45-46. TS_CTRL, AFE_TRIM and COUNTS are set in run() */
    {TS_PATH, 0x00E6}, {INPUTS, 0x0700 /* p.90: IN5 and IN6 as a pair on channel 1 */}, {CATHODE, 0}, {LED_12, 0},
    {LED_34, 0}, {PERIOD, 0x1000}, {INTEG_SETUP, 0x0203}, {INTEG_OS, 0x01A0}, {MOD_PULSE, 0x0210}, {PATTERN, 0},
    {ADC_OFF1, 0}, {ADC_OFF2, 0}, {DATA_FORMAT, 0x0003}, {LIT_FORMAT, 0}, {DECIMATE, 0},
};
static const rv_t touch[] = { /* three-electrode lead-off, time slot B, p.47-48 */
    {TS_CTRL, CH2_EN | SUBSAMPLE}, {TS_PATH, 0x40DA}, {INPUTS, 0x5000 /* IN7 to channel 1, IN8 to channel 2 */},
    {CATHODE, 0x5A45}, {AFE_TRIM, 0xE212}, {LED_12, 0}, {LED_34, 0}, {COUNTS, 0x0110}, {PERIOD, 0}, {INTEG_SETUP, 0x0003},
    {INTEG_OS, 0x0216}, {MOD_PULSE, 0x0210}, {PATTERN, 0}, {ADC_OFF1, 0}, {ADC_OFF2, 0}, {DATA_FORMAT, 0}, {LIT_FORMAT, 0},
    {DECIMATE, SLOW},
};
/* 0.92 fC per count at 200 k (7.6 pC fill one conversion, p.34), 470 pF across the inputs */
#define UV_FINE (2 * 0.92f / 470 * 1000)
#define UV_COARSE (8 * 0.92f / 470 * 1000 / 0.98f) /* 12 pulses empty 98% of the capacitor */
#define N_FINE 2
#define N_COARSE 12
#define TOUCH_MIN 2000 /* counts above "open". loop0's estimate; measure it on dry skin */

/* low-light ladder */
#define AGC_HIGH 0.80f     /* TIA100: less current */
#define AGC_LOW 0.25f      /* TIA100: more current, then TIA200 */
#define AGC_DOWN200 0.60f  /* TIA200 -> TIA100 (gives 0.30, above AGC_LOW: no bouncing) */
#define AGC_FLOAT_IN 0.05f /* TIA200 -> float */
#define AGC_FLOAT_OUT 0.08f/* float -> TIA200, as the share TIA200 would read */
#define FLOAT_BLOCK_S 60   /* after ambient light drove us out of float mode */
/* share a TIA200 pulse would read for one share of a float pulse: (I_cont * 2 us) / (I_float * 32 us) */
#define FLOAT_TO_CONT ((ADPD_GREEN_CODE_MAX * 2.0f) / (ADPD_FLOAT_CODE_MAX * (float)ADPD_FLOAT_LED_WIDTH))
#define FLOAT_LIT (ADPD_FLOAT_REPEATS / 2)
#define FLOAT_DARK_MAX (ADPD_BURSTS * FLOAT_LIT * (8192.0f + 0.7f * FS_PULSE)) /* ambient eats the headroom above this */

static int addr_bytes(uint8_t *b, uint16_t reg) { /* p.26-27: short form up to 0x7F, else long form with the top bit set */
    if (reg <= 0x7F) {
        b[0] = (uint8_t)reg;
        return 1;
    }
    b[0] = (uint8_t)(0x80 | reg >> 8);
    b[1] = (uint8_t)reg;
    return 2;
}
int adpd4101_write(adpd4101_t *d, uint16_t reg, uint16_t v) {
    uint8_t b[4];
    int a = addr_bytes(b, reg);
    b[a] = (uint8_t)(v >> 8);
    b[a + 1] = (uint8_t)v;
    return d->bus.write(d->bus.ctx, b, (size_t)a + 2) ? ADPD_BUS : 0;
}
static int read_n(adpd4101_t *d, uint16_t reg, uint8_t *v, size_t n) {
    uint8_t b[2];
    int a = addr_bytes(b, reg);
    return d->bus.write_read(d->bus.ctx, b, (size_t)a, v, n) ? ADPD_BUS : 0;
}
int adpd4101_read(adpd4101_t *d, uint16_t reg, uint16_t *v) {
    uint8_t b[2];
    int e = read_n(d, reg, b, 2);
    *v = e ? 0 : (uint16_t)(b[0] << 8 | b[1]);
    return e;
}
#define TRY(x)          \
    do {                \
        int e_ = (x);   \
        if (e_)         \
            return e_;  \
    } while (0)
static int set(adpd4101_t *d, uint16_t reg, uint16_t val) { /* write, then prove that it arrived */
    uint16_t v;
    TRY(adpd4101_write(d, reg, val));
    TRY(adpd4101_read(d, reg, &v));
    return v == val ? 0 : ADPD_NOT_SET;
}
static int table(adpd4101_t *d, uint16_t base, const rv_t *t, size_t n) {
    for (size_t i = 0; i < n; i++)
        TRY(set(d, (uint16_t)(base + t[i].reg), t[i].val));
    return 0;
}
#define TABLE(d, base, t) table(d, base, t, sizeof(t) / sizeof *(t))
static int clocks(adpd4101_t *d) { /* p.22. Untrimmed clocks would put a scale error on every heart rate */
    uint16_t lo, hi, v;
    d->osc_hz = 1e6f;
    d->osc32 = 0x80;
    if (!d->bus.pulse)
        return 0; /* nominal speed: the caller chose not to measure */
    TRY(adpd4101_write(d, OSC1M, 0x06B2));       /* CLK_CAL_ENA */
    TRY(adpd4101_write(d, GPIO_CFG, 1 << 3));    /* GPIO1 is an input (p.86) */
    TRY(adpd4101_write(d, GPIO_EXT, 1 << 4));    /* and it takes the time stamps (p.88) */
    d->bus.sleep_ms(d->bus.ctx, 5);
    TRY(adpd4101_write(d, OSC32K, 0x8012));
    uint32_t a = d->bus.pulse(d->bus.ctx);
    d->bus.sleep_ms(d->bus.ctx, 1);
    TRY(adpd4101_read(d, OSC32K, &v));
    if (v & 0x8000)
        return ADPD_CLOCK; /* the pulse never arrived */
    TRY(adpd4101_write(d, OSC32K, 0x8012));
    d->bus.sleep_ms(d->bus.ctx, 500);
    uint32_t us = d->bus.pulse(d->bus.ctx) - a;
    d->bus.sleep_ms(d->bus.ctx, 1);
    TRY(adpd4101_read(d, STAMP_L, &lo));
    TRY(adpd4101_read(d, STAMP_L + 1, &hi));
    float hz = us ? ((uint32_t)hi << 16 | lo) * 1e6f / us : 0;
    if (hz < 0.8e6f || hz > 1.2e6f)
        return ADPD_CLOCK;
    d->osc_hz = hz;
    float best = 1e9f;
    for (int bit = 0x80, trim = 0; bit; bit >>= 1) { /* a higher trim runs faster: search for 32 MHz */
        TRY(adpd4101_write(d, OSC32M, (uint16_t)(trim | bit)));
        TRY(adpd4101_write(d, OSC32M_CAL, 0x8000));
        v = 0x8000;
        for (int i = 0; i < 20 && v & 0x8000; i++) {
            d->bus.sleep_ms(d->bus.ctx, 1);
            TRY(adpd4101_read(d, OSC32M_CAL, &v));
        }
        if (v & 0x8000)
            return ADPD_CLOCK;
        float err = v / 128.0f * hz - 32e6f;
        if (fabsf(err) < best) {
            best = fabsf(err);
            d->osc32 = (uint8_t)(trim | bit);
        }
        if (err < 0)
            trim |= bit;
    }
    if (best > 3e6f)
        return ADPD_CLOCK;
    TRY(adpd4101_write(d, OSC32M, d->osc32));
    TRY(set(d, GPIO_EXT, 0));
    return adpd4101_write(d, OSC1M, 0x02B2); /* measuring circuit off again */
}
static int clamp(int c, int cap) {
    return c < 1 ? 1 : c > cap ? cap : c;
}
int adpd4101_init(adpd4101_t *d) {
    uint16_t id = 0;
    int e = ADPD_BUS;
    d->mode = ADPD_STOP;
    d->level = ADPD_TIA100;
    d->failed = false;
    d->epoch++; /* a new light configuration */
    d->ppg_new = d->open_known = false;
    d->ecg_n = d->touch_n = d->float_block = 0;
    for (int i = 0; i < 10 && (id & 0xFF) != 0xC2; i++) {
        e = adpd4101_read(d, CHIP_ID, &id);
        d->bus.sleep_ms(d->bus.ctx, 5);
    }
    if (e || (id & 0xFF) != 0xC2)
        return e ? e : ADPD_WRONG_CHIP;
    TRY(adpd4101_write(d, SYS_CTL, 0x8000));
    d->bus.sleep_ms(d->bus.ctx, 5);
    TRY(TABLE(d, 0, common));
    d->led = (uint8_t)ADPD_CODE(10);
    TRY(clocks(d));
    TRY(set(d, GPIO01, GPIO0_INTX));
    return set(d, GPIO_CFG, GPIO_RUN);
}
/* the LED current code of the green slot at the present step of the ladder */
static int green_code(const adpd4101_t *d) {
    return d->level == ADPD_FLOAT ? ADPD_FLOAT_CODE_MAX
         : d->level == ADPD_TIA200 ? ADPD_GREEN_CODE_MAX : clamp(d->led, ADPD_GREEN_CODE_MAX);
}
int adpd4101_bursts(const adpd4101_t *d) {
    return d->mode == ADPD_PPG && d->level != ADPD_TIA100 ? ADPD_BURSTS : 1;
}
static int rate(adpd4101_t *d) { /* time slot rate and what the green slot does with it. In standby only */
    bool two = d->mode == ADPD_PPG_ECG;
    int n = adpd4101_bursts(d);
    uint32_t t = (uint32_t)lroundf(d->osc_hz / (float)(two ? ADPD_ECG_HZ : ADPD_PPG_HZ * n));
    TRY(adpd4101_write(d, TS_FREQ, (uint16_t)t));
    TRY(adpd4101_write(d, TS_FREQH, (uint16_t)(t >> 16)));
    /* without SUBSAMPLE, n rounds are added up to one result (p.20) */
    return set(d, (two ? SLOT(2) : SLOT(0)) + DECIMATE, two ? SLOW : (uint16_t)((n - 1) << 4));
}
static float gain_k(const adpd4101_t *d) {
    return d->level == ADPD_TIA100 ? 100.0f : 200.0f;
}
static int green_slot(adpd4101_t *d, uint16_t base) { /* table, gain and current for the present step */
    int c = green_code(d);
    if (d->level == ADPD_FLOAT) {
        TRY(TABLE(d, base, fl));
        TRY(set(d, base + AFE_TRIM, 0x02C0));                 /* 0.8855 V, 200 k both channels */
    } else {
        TRY(TABLE(d, base, ppg));
        TRY(set(d, base + INTEG_OS, d->integ ? d->integ : 0x0214));
        TRY(set(d, base + AFE_TRIM, d->level == ADPD_TIA200 ? 0x03C0 : 0x03C9)); /* 1.265 V, 200 k or 100 k (p.92) */
    }
    TRY(set(d, base + LED_34, 0));
    return set(d, base + LED_12, (uint16_t)(c << 8 | c));     /* green on LED1A (low byte) and LED2A (high byte) */
}
static int go(adpd4101_t *d, bool on) {
    uint16_t slots = d->mode == ADPD_PPG_ECG || d->mode == ADPD_COLOR ? 0x0200 : 0; /* TIMESLOT_EN: ABC or A (p.70) */
    return adpd4101_write(d, OPMODE, slots | on);
}
static int failed(adpd4101_t *d, int e) {
    if (e) {
        (void)adpd4101_write(d, OPMODE, 0); /* best effort */
        d->mode = ADPD_STOP;
        d->failed = true;
        d->ppg_new = false;
        d->epoch++;
    }
    return e;
}
static int configure(adpd4101_t *d, adpd4101_mode_t m) {
    TRY(adpd4101_write(d, OPMODE, 0)); /* p.24: settings may change only in standby */
    if (m != d->mode) {
        d->ecg_high = false; /* start each recording on the fine setting */
        d->epoch++;
    }
    d->mode = m;
    d->ecg_n = d->touch_n = d->ecg_clip = 0;
    d->ppg_new = false;
    d->agc_wait = ADPD_PPG_HZ;
    d->ecg_skip = ADPD_ECG_HZ / 4;
    if (m == ADPD_STOP)
        return adpd4101_write(d, INT_ENABLE_XD, 0);
    if (m != ADPD_PPG && d->level == ADPD_FLOAT) {
        d->level = ADPD_TIA200; /* float mode runs only on its own */
        d->epoch++;
    }
    bool two = m == ADPD_PPG_ECG;
    uint16_t at = two ? SLOT(2) : SLOT(0);
    TRY(set(d, at + TS_CTRL, CH2_EN | (two ? SUBSAMPLE : 0)));
    if (m == ADPD_COLOR) /* green A, red B, infrared C: fixed 100 k, raw values only */
        d->level = ADPD_TIA100;
    TRY(rate(d));
    if (m == ADPD_COLOR) {
        int g = clamp(d->led, ADPD_GREEN_CODE_MAX), r = clamp(d->led, ADPD_REDIR_CODE_MAX);
        for (int s = 0; s < 3; s++) {
            TRY(TABLE(d, SLOT(s), ppg));
            TRY(set(d, SLOT(s) + TS_CTRL, CH2_EN));
            TRY(set(d, SLOT(s) + DECIMATE, 0));
            TRY(set(d, SLOT(s) + INTEG_OS, d->integ ? d->integ : 0x0214));
            TRY(set(d, SLOT(s) + AFE_TRIM, 0x03C9));
        }
        TRY(set(d, SLOT(0) + LED_12, (uint16_t)(g << 8 | g)));
        TRY(set(d, SLOT(0) + LED_34, 0));
        TRY(set(d, SLOT(1) + LED_12, (uint16_t)((B_SIDE | r) << 8 | (B_SIDE | r)))); /* red: LED1B, LED2B */
        TRY(set(d, SLOT(1) + LED_34, 0));
        TRY(set(d, SLOT(2) + LED_12, 0));
        TRY(set(d, SLOT(2) + LED_34, (uint16_t)(r << 8 | r)));                       /* infrared: LED3A, LED4A */
    } else {
        TRY(green_slot(d, at));
    }
    if (two) {
        TRY(TABLE(d, SLOT(0), ecg));
        TRY(set(d, TS_CTRL, d->ecg_high ? 0x0400 : 0));       /* 6.5 k or 500 ohm (p.46) */
        TRY(set(d, AFE_TRIM, d->ecg_high ? 0x02C3 : 0x02C1)); /* 25 k or 100 k, 0.8855 V */
        TRY(set(d, COUNTS, 0x0100 | (d->ecg_high ? N_COARSE : N_FINE)));
        TRY(TABLE(d, SLOT(1), touch));
    }
    TRY(adpd4101_write(d, FIFO_STATUS, 0x8000)); /* empty the buffer */
    TRY(adpd4101_write(d, INT_DATA, 0x0FFF));
    TRY(set(d, INT_ENABLE_XD, (uint16_t)(1u << (m == ADPD_PPG ? 0 : 2)))); /* data ready of the green slot; colour: the last (p.77) */
    return go(d, true);
}
int adpd4101_run(adpd4101_t *d, adpd4101_mode_t m) {
    return failed(d, configure(d, m));
}
static uint32_t le_pair(const uint8_t *b) { /* 32-bit register pair: low half first, each half MSB first */
    return (uint32_t)b[2] << 24 | (uint32_t)b[3] << 16 | (uint32_t)b[0] << 8 | b[1];
}
/* signal of both channels (and dark, float mode) of one slot, held so that they belong to the same moment (p.21) */
static int slot_values(adpd4101_t *d, int s, uint32_t v[2], uint32_t dark[2]) {
    uint8_t b[16];
    TRY(adpd4101_write(d, DATA_HOLD, (uint16_t)(1u << s)));
    int e = read_n(d, (uint16_t)(SIGNAL_A + 8 * s), b, dark ? 16 : 8);
    int e2 = adpd4101_write(d, DATA_HOLD, 0);
    TRY(e);
    for (int i = 0; i < 2; i++) {
        v[i] = le_pair(b + 4 * i);
        if (dark)
            dark[i] = le_pair(b + 8 + 4 * i);
    }
    return e2;
}
static bool heart(adpd4101_t *d, uint32_t raw) { /* false = the setting must change */
    int n = d->ecg_high ? N_COARSE : N_FINE;
    float x = (float)raw - 8192.0f * n;
    if (d->ecg_skip) {
        d->ecg_skip--;
        d->ecg_dc = x;
        return true;
    }
    if (!d->ecg_high) { /* the first pulse carries nearly everything, so one conversion is the limit */
        d->ecg_clip = fabsf(x) > 7600 ? d->ecg_clip + 1 : 0;
        if (d->ecg_clip > ADPD_ECG_HZ / 10)
            return false;
    }
    d->ecg_dc += 0.01221f * (x - d->ecg_dc); /* 0.5 Hz high-pass: 0.0125 at 250 Hz */
    if (d->ecg_n == 128)
        memmove(d->ecg, d->ecg + 1, 127 * sizeof *d->ecg), d->ecg_n--;
    d->ecg[d->ecg_n++] = (x - d->ecg_dc) * (d->ecg_high ? UV_COARSE : UV_FINE);
    return true;
}
static int green_sample(adpd4101_t *d, int s) {
    uint32_t v[2], dark[2] = {0, 0};
    bool f = d->level == ADPD_FLOAT;
    TRY(slot_values(d, s, v, f ? dark : NULL));
    float lit = (f ? FLOAT_LIT : ADPD_PULSES) * adpd4101_bursts(d), width = f ? ADPD_FLOAT_LED_WIDTH : 2.0f;
    float ma = 2.0f * green_code(d) * 200.0f / 127.0f;
    for (int i = 0; i < 2; i++) {
        float pc = (float)v[i] * 0.92e-3f * (200.0f / gain_k(d)) / lit; /* charge per lit pulse, pC */
        d->ppg_ch[i] = pc / (width * ma) * ADPD_NORM_PER_CTR; /* pC / (us * mA) = uA / mA */
    }
    d->ppg = d->ppg_ch[0] + d->ppg_ch[1];
    d->ppg_peak = (float)(v[0] > v[1] ? v[0] : v[1]) / (FS_PULSE * lit);
    d->ambient_high = f && (dark[0] > FLOAT_DARK_MAX || dark[1] > FLOAT_DARK_MAX);
    d->ppg_new = true;
    return 0;
}
int adpd4101_poll(adpd4101_t *d) {
    uint16_t st;
    uint32_t v[2];
    if (d->mode == ADPD_STOP)
        return 0;
    bool two = d->mode == ADPD_PPG_ECG;
    TRY(adpd4101_read(d, INT_DATA, &st));
    int s = two ? 2 : 0;
    if (d->mode == ADPD_COLOR) {
        if (st >> 2 & 1) {
            for (int k = 0; k < 3; k++) {
                if (k == 0) { /* green keeps feeding the heart rate */
                    TRY(green_sample(d, 0));
                }
                TRY(slot_values(d, k, v, NULL));
                d->color[k] = v[0] + v[1];
            }
        }
        return 0;
    }
    if (st >> s & 1)
        TRY(green_sample(d, s));
    if (!two)
        return 0;
    if (st >> 1 & 1) {
        TRY(slot_values(d, 1, v, NULL));
        d->touch_n++;
        for (int i = 0; i < 2; i++)
            d->touch[i] = d->touch_n < 3 ? (float)v[i] : d->touch[i] + 0.4f * ((float)v[i] - d->touch[i]);
    }
    TRY(adpd4101_read(d, FIFO_STATUS, &st));
    if (st & 0x2000) { /* it overflowed: samples are missing, so start again (p.72) */
        int e = adpd4101_run(d, d->mode);
        return e ? e : ADPD_LOST;
    }
    for (int left = (st & 0x7FF) / 3; left > 0;) {
        uint8_t b[48];
        int n = left < 16 ? left : 16;
        TRY(read_n(d, FIFO_DATA, b, (size_t)(3 * n)));
        left -= n;
        for (int i = 0; i < n; i++) /* p.21 Table 14: bits 15-8, 7-0, 23-16 */
            if (!heart(d, (uint32_t)b[3 * i + 2] << 16 | (uint32_t)b[3 * i] << 8 | b[3 * i + 1])) {
                d->ecg_high = true;
                return adpd4101_run(d, d->mode);
            }
    }
    return 0;
}
int adpd4101_ppg(adpd4101_t *d, float *light_out) {
    if (!d->ppg_new)
        return ADPD_NONE;
    d->ppg_new = false;
    *light_out = d->ppg;
    return 0;
}
int adpd4101_ecg_uv(adpd4101_t *d, int16_t *uv, int max) {
    int n = d->ecg_n < max ? d->ecg_n : max;
    for (int i = 0; i < n; i++) {
        float v = d->ecg[i];
        uv[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    d->ecg_n -= n;
    memmove(d->ecg, d->ecg + n, (size_t)d->ecg_n * sizeof *d->ecg);
    return n;
}
static int look(adpd4101_t *d) { /* a short run of the touch test when no recording is on */
    adpd4101_mode_t was = d->mode;
    int e = adpd4101_run(d, ADPD_PPG_ECG);
    for (int i = 0; !e && i < 8; i++) {
        d->bus.sleep_ms(d->bus.ctx, 32);
        e = adpd4101_poll(d);
    }
    int got = d->touch_n, e2 = adpd4101_run(d, was);
    return e ? e : e2 ? e2 : got >= 4 ? 0 : ADPD_NONE;
}
int adpd4101_contact(adpd4101_t *d) {
    if (!d->open_known)
        return ADPD_NONE;
    if (d->mode != ADPD_PPG_ECG)
        TRY(look(d));
    else if (d->touch_n < 4)
        return 0; /* still settling: not touched yet */
    return d->touch[0] - d->open[0] > TOUCH_MIN && d->touch[1] - d->open[1] > TOUCH_MIN; /* p.47: skin raises both */
}
int adpd4101_learn_open(adpd4101_t *d) {
    TRY(look(d));
    for (int i = 0; i < 2; i++) /* open is the lowest reading there can be, so a hand on it now cannot spoil it for good */
        if (!d->open_known || d->touch[i] < d->open[i])
            d->open[i] = d->touch[i];
    d->open_known = true;
    return 0;
}
int adpd4101_agc(adpd4101_t *d) {
    if (d->float_block > 0)
        d->float_block--;
    if (d->mode != ADPD_PPG) /* changing the light needs standby, which would break a recording */
        return 0;
    if (d->agc_wait > 0) {
        d->agc_wait--;
        return 0;
    }
    float p = d->ppg_peak;
    int code = d->led;
    adpd4101_level_t level = d->level;
    switch (d->level) {
    case ADPD_FLOAT:
        if (d->ambient_high || p > AGC_HIGH || p * FLOAT_TO_CONT > AGC_FLOAT_OUT) {
            level = ADPD_TIA200;
            if (d->ambient_high)
                d->float_block = FLOAT_BLOCK_S * ADPD_PPG_HZ;
        }
        break;
    case ADPD_TIA200:
        if (p > AGC_DOWN200) {
            level = ADPD_TIA100;
            code = ADPD_GREEN_CODE_MAX;
        } else if (p < AGC_FLOAT_IN && !d->float_block) {
            level = ADPD_FLOAT;
        }
        break;
    default:
        if (p > AGC_HIGH)
            code = clamp(code * 3 / 4, ADPD_GREEN_CODE_MAX);
        else if (p < AGC_LOW) {
            if (code < ADPD_GREEN_CODE_MAX)
                code = clamp(code * 5 / 4 + 1, ADPD_GREEN_CODE_MAX);
            else
                level = ADPD_TIA200;
        }
    }
    if (level == d->level && code == d->led)
        return 0;
    d->level = level;
    d->led = (uint8_t)code;
    d->epoch++;
    d->agc_wait = 2 * ADPD_PPG_HZ;
    d->ppg_new = false;
    int e = go(d, false);
    e = e ? e : rate(d);
    e = e ? e : green_slot(d, SLOT(0));
    e = e ? e : adpd4101_write(d, INT_DATA, 0x0FFF);
    e = e ? e : go(d, true);
    return failed(d, e);
}
int adpd4101_tune(adpd4101_t *d) { /* p.30: the best start gives the largest reading. Whole microseconds first, then 31.25 ns steps */
    uint16_t best = 0;
    float top = -1;
    int from = 14 << 5, to = 22 << 5, step = 32;
    d->level = ADPD_TIA100;
    for (int pass = 0; pass < 2; pass++) {
        for (int k = from; k <= to; k += step) {
            d->integ = (uint16_t)k;
            TRY(adpd4101_run(d, ADPD_PPG));
            d->bus.sleep_ms(d->bus.ctx, 90);
            TRY(adpd4101_poll(d));
            if (d->ppg_new && d->ppg > top) {
                top = d->ppg;
                best = (uint16_t)k;
            }
        }
        from = best - 32, to = best + 32, step = 1;
    }
    d->integ = best;
    TRY(adpd4101_run(d, ADPD_PPG));
    return best;
}
