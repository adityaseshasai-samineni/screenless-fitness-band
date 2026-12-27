/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0 (firmware/drivers/adpd4100.h).
 * CHANGED for the DIY Band firmware (2026-12): ADPD4101 over I2C, our pin map and LEDs, 32 / 256 Hz,
 * data-ready on GPIO0, time stamp on GPIO1, colour mode, three-step low-light ladder with float LED mode.
 *
 * ADPD4101 optical and ECG front end (Analog Devices). Plain C, no OS calls.
 * "p.N" = page of the ADPD4100/ADPD4101 datasheet Rev 0. Nothing here has run on silicon. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ADPD_I2C_ADDR 0x24
#define ADPD_PPG_HZ 32
#define ADPD_ECG_HZ 256
/* The next values may be overridden at compile time (-D...), e.g. for version B. Current caps only downwards. */
#ifndef ADPD_PULSES
#define ADPD_PULSES 16       /* continuous mode: light pulses in one sample. Even, for integrator chopping */
#endif
#ifndef ADPD_BURSTS
#define ADPD_BURSTS 1        /* most bursts of ADPD_PULSES in one sample, evenly spaced; the chip adds them up (p.20, block sum).
                              * 2 = twice the light from the same LED capacitors, for twice the LED power: used only on the
                              * weak-signal steps of the ladder (TIA200, float), never in ECG or colour mode */
#endif
_Static_assert(ADPD_BURSTS == 1 || ADPD_BURSTS == 2 || ADPD_BURSTS == 4, "bursts: 1, 2 or 4");
#define ADPD_REF_PULSES 16   /* of the output unit: stays, so that the gate's levels mean the same */
_Static_assert(ADPD_PULSES >= 2 && ADPD_PULSES <= 254 && ADPD_PULSES % 2 == 0, "continuous pulses: even, 2..254");

/* LED current limits (mA). Current of one driver = code * 200 / 127 mA (p.17, p.96). */
#ifndef ADPD_GREEN_MAX_MA
#define ADPD_GREEN_MAX_MA 100        /* per LED */
#endif
#ifndef ADPD_REDIR_MAX_MA
#define ADPD_REDIR_MAX_MA 50         /* per LED, red and infrared */
#endif
#ifndef ADPD_TOTAL_MAX_MA
#define ADPD_TOTAL_MAX_MA 400        /* all drivers of one time slot (p.3, p.17) */
#endif
#ifndef ADPD_FLOAT_TOTAL_MAX_MA
#define ADPD_FLOAT_TOTAL_MAX_MA 50   /* float mode: what the LED capacitor bank can give for 32 us */
#endif
_Static_assert(ADPD_GREEN_MAX_MA <= 100 && ADPD_REDIR_MAX_MA <= 50 && ADPD_TOTAL_MAX_MA <= 400 &&
               ADPD_FLOAT_TOTAL_MAX_MA <= 50, "a current cap may only be lowered");
#define ADPD_CODE(ma) ((ma) * 127 / 200) /* rounds down */
#define ADPD_GREEN_CODE_MAX ADPD_CODE(ADPD_GREEN_MAX_MA)
#define ADPD_REDIR_CODE_MAX ADPD_CODE(ADPD_REDIR_MAX_MA)
#define ADPD_FLOAT_CODE_MAX ADPD_CODE(ADPD_FLOAT_TOTAL_MAX_MA / 2) /* two LEDs lit */
_Static_assert(2 * ADPD_GREEN_CODE_MAX * 200 <= ADPD_TOTAL_MAX_MA * 127, "green over the total limit");
_Static_assert(2 * ADPD_REDIR_CODE_MAX * 200 <= ADPD_TOTAL_MAX_MA * 127, "red/IR over the total limit");
_Static_assert(2 * ADPD_FLOAT_CODE_MAX * 200 <= ADPD_FLOAT_TOTAL_MAX_MA * 127, "float mode over its limit");

/* float LED mode timing, us after the end of the preconditioning (p.32-34, Table 20) */
#define ADPD_FLOAT_REPEATS 8   /* NUM_REPEAT: a multiple of 4; half of these pulses are lit */
#define ADPD_FLOAT_LED_OFFSET 16
#ifndef ADPD_FLOAT_LED_WIDTH
#define ADPD_FLOAT_LED_WIDTH 32  /* us */
#endif
/* the connect pulse starts 2 us after the light ends: at 50 us for the 32 us pulse */
#define ADPD_FLOAT_MOD_OFFSET (ADPD_FLOAT_LED_OFFSET + ADPD_FLOAT_LED_WIDTH + 2)
#define ADPD_FLOAT_MOD_WIDTH 2
#define ADPD_FLOAT_MIN_PERIOD (ADPD_FLOAT_MOD_OFFSET + ADPD_FLOAT_MOD_WIDTH) /* every float = 50 us */
_Static_assert(ADPD_FLOAT_LED_WIDTH >= 2 && ADPD_FLOAT_LED_WIDTH <= 32, "float light pulse: 2..32 us");
_Static_assert(ADPD_FLOAT_REPEATS % 4 == 0, "float pulses come in groups of four");
_Static_assert(ADPD_FLOAT_LED_OFFSET >= 16 && ADPD_FLOAT_LED_OFFSET + ADPD_FLOAT_LED_WIDTH <= ADPD_FLOAT_MOD_OFFSET, "LED must be over before the connect pulse");

/* Output unit of adpd4101_ppg(): counts that both channels together would give at the reference setting
 * (both green LEDs at the cap, 16 pulses of 2 us, 200 k), for the current transfer ratio measured.
 * = CTR [uA/mA] * ADPD_NORM_PER_CTR. CTR 0.03 -> 2.07e5. */
#define ADPD_NORM_PER_CTR ((2.0f * ADPD_GREEN_CODE_MAX * 200.0f / 127.0f) * ADPD_REF_PULSES * 2.0f * 1000.0f / 0.92f)

enum { ADPD_OK = 0, ADPD_NONE = -1, ADPD_BUS = -2, ADPD_WRONG_CHIP = -3, ADPD_NOT_SET = -4, ADPD_LOST = -5, ADPD_CLOCK = -6 };

typedef struct {
    /* I2C, 7-bit address 0x24, up to 400 kHz. Both return 0 on success */
    int (*write)(void *ctx, const uint8_t *buf, size_t n);
    int (*write_read)(void *ctx, const uint8_t *wbuf, size_t wn, uint8_t *rbuf, size_t rn);
    void (*sleep_ms)(void *ctx, int ms);
    uint32_t (*pulse)(void *ctx); /* one short high pulse on GPIO1; returns the time of its rising edge, us. NULL = no calibration */
    void *ctx;
} adpd4101_bus_t;

typedef enum { ADPD_STOP, ADPD_PPG, ADPD_PPG_ECG, ADPD_COLOR } adpd4101_mode_t;
typedef enum { ADPD_TIA100, ADPD_TIA200, ADPD_FLOAT } adpd4101_level_t;

typedef struct {
    adpd4101_bus_t bus;
    adpd4101_mode_t mode;
    adpd4101_level_t level; /* low-light ladder */
    uint16_t integ;   /* integrator start, 0 = default. Set it once from adpd4101_tune() */
    float osc_hz;     /* measured speed of the chip's 1 MHz clock */
    uint8_t osc32;    /* trim found for its 32 MHz clock */
    uint8_t led;      /* green LED current code at level TIA100 */
    uint16_t epoch;   /* goes up with every change of the light configuration */
    /* results */
    float ppg;        /* normalised green, see ADPD_NORM_PER_CTR */
    float ppg_ch[2];  /* the same per channel (photodiodes 1+3, 2+4); ppg is their sum */
    float ppg_peak;   /* the larger channel as a share of full scale */
    bool ppg_new, ambient_high;
    uint32_t color[3]; /* green, red, infrared: raw counts of both channels. ADPD_COLOR only */
    float ecg[128];    /* microvolts, slow drift removed */
    int ecg_n, ecg_skip, ecg_clip;
    bool ecg_high;
    float ecg_dc;
    float touch[2], open[2];
    int touch_n;
    bool open_known;
    int agc_wait, float_block;
    bool failed; /* a transfer failed during a configuration: the chip's state is unknown. adpd4101_init() again */
} adpd4101_t;

int adpd4101_init(adpd4101_t *d);
int adpd4101_run(adpd4101_t *d, adpd4101_mode_t m);
int adpd4101_bursts(const adpd4101_t *d);                  /* in one light sample, at present */
int adpd4101_poll(adpd4101_t *d);                          /* ADPD_PPG_HZ times a second, or on the data-ready line */
int adpd4101_ppg(adpd4101_t *d, float *light);             /* ADPD_OK = new normalised green sample */
int adpd4101_ecg_uv(adpd4101_t *d, int16_t *uv, int max);  /* returns count */
int adpd4101_contact(adpd4101_t *d);                       /* 1 touched, 0 open, negative = cannot tell */
int adpd4101_learn_open(adpd4101_t *d);                    /* call with nothing on the electrodes */
int adpd4101_agc(adpd4101_t *d);                           /* once per light sample: the low-light ladder */
int adpd4101_tune(adpd4101_t *d);                          /* bench only, over a still white target */
int adpd4101_read(adpd4101_t *d, uint16_t reg, uint16_t *v);
int adpd4101_write(adpd4101_t *d, uint16_t reg, uint16_t v);
