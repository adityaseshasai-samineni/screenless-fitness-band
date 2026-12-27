/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0
 * CHANGED for the DIY Band firmware (2026-12): lp0_ppg and the four-light patterns removed; 32 Hz / 256 Hz rates; raw_on flag. See NOTICE.md. */
/* LOOPØ core: signal processing, log, safety and protocol. Plain C, no OS calls,
 * so the same code runs on the band and in the host tests. */
#pragma once
#include "lp0_protocol.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- signal processing (loop0's pulse estimator lp0_ppg was removed: heart rate comes from lib/hr) ---- */
#define LP0_PPG_HZ 32 /* light and motion sample rate */
typedef struct {
    float g, avg;
    uint32_t t, last;
    bool high;
    uint32_t steps;
    float activity;
} lp0_motion_t;
void lp0_motion_push(lp0_motion_t *m, float ax_g, float ay_g, float az_g); /* 32 Hz */

#define LP0_ECG_HZ 256
#define LP0_ECG_MA 38     /* 150 ms of slope energy (38 samples = 148 ms at 256 Hz) */
#define LP0_ECG_SEARCH 61 /* look back this far for the R peak: 60 samples at 250 Hz */
typedef struct {
    float hp, d[4], ma[LP0_ECG_MA], xr[64];
    int mi;
    float sum, spk, npk, pp1, pp2;
    uint32_t t, last;
    int beats;
    float rr[8];
    int rn;
    float hr;
} lp0_ecg_t;
bool lp0_ecg_push(lp0_ecg_t *e, float mv); /* true on each beat */

/* ---- log: 20-byte records in a ring of flash sectors ---- */
typedef struct {
    int (*read)(uint32_t a, void *b, size_t n);
    int (*write)(uint32_t a, const void *b, size_t n);
    int (*erase)(uint32_t a);
    uint32_t size, sector;
} lp0_flash_t;
typedef struct {
    const lp0_flash_t *f;
    uint32_t next, first, slots, per;
    uint32_t wipe, wipe0; /* sectors still to erase after lp0_log_clear, and where it began */
} lp0_log_t;
#define LP0_REC 20
int lp0_log_open(lp0_log_t *l, const lp0_flash_t *f); /* finds the end after a reset */
int lp0_log_add(lp0_log_t *l, lp0_log_record_t *r);
int lp0_log_get(lp0_log_t *l, uint32_t index, lp0_log_record_t *r); /* 0 ok, -1 missing or damaged */
int lp0_log_clear(lp0_log_t *l); /* empty at once; lp0_log_tick erases the old sectors, 45 ms each */
void lp0_log_tick(lp0_log_t *l); /* every tick: erases at most one sector */

/* ---- safety ---- */
typedef struct {
    bool charging, led_on, ecg_on, fault;
    uint32_t led_since, ecg_until, last_frame;
    uint8_t ecg_phase; /* 0 idle, 1 waiting for a finger, 2 recording */
    uint32_t ecg_len, lift_at;
} lp0_safety_t;
#define LP0_LED_STUCK_MS 2000
#define LP0_ECG_WAIT_MS 10000 /* how long to wait for the finger */
#define LP0_ECG_LIFT_MS 500   /* a lift longer than this ends the recording */
/* Call every 100 ms at most. Clears what must stop. Returns true if anything was switched off. */
bool lp0_safety_tick(lp0_safety_t *s, uint32_t now_ms, bool charging);
bool lp0_safety_ecg_allowed(const lp0_safety_t *s);

/* ---- protocol engine ---- */
typedef struct lp0_dev {
    void *ctx;
    void (*send)(struct lp0_dev *d, const uint8_t *frame, size_t n);
    int (*haptic)(struct lp0_dev *d, uint8_t effect);
    int (*light)(struct lp0_dev *d, const uint8_t level[4], uint16_t ms); /* 0..255 each */
    int (*battery)(struct lp0_dev *d);                                    /* show it on the four lights */
    int (*contact)(struct lp0_dev *d); /* is skin on the metal frame? 1 yes, 0 no, -1 cannot tell */
    int (*ecg)(struct lp0_dev *d, bool on);
    void (*set_time)(struct lp0_dev *d, uint32_t unix_s, int16_t tz_min);
    bool (*room)(struct lp0_dev *d); /* may another data frame go out now? NULL = always */
    lp0_log_t *log;
    struct lp0_raw *raw; /* NULL = no raw log */
    lp0_safety_t *safety;
    lp0_info_t info;
    uint8_t stream, seq;
    bool raw_on; /* raw recording: off until the phone switches it on. The app reads it and flushes when it goes off */
    uint32_t now_ms;
    uint32_t log_pos, log_left;
    uint32_t raw_pos, raw_left;
    int raw_len, raw_off;
    uint32_t unix_s;                 /* the clock, set by the app every tick */
    uint32_t alarm_at, alarm_t0, alarm_buzz; /* alarm_at = clock time, 0 = none */
    uint8_t alarm_effect;
    bool alarm_on;
} lp0_dev_t;
uint16_t lp0_crc16(const uint8_t *d, size_t n);
size_t lp0_frame(uint8_t *out, uint8_t type, uint8_t seq, const uint8_t *pl, uint8_t n);
void lp0_event(lp0_dev_t *d, uint8_t type, const uint8_t *pl, uint8_t n);
void lp0_receive(lp0_dev_t *d, const uint8_t *frame, size_t n);
/* Call every tick. Starts the clock when the finger arrives and ends the recording when it lifts.
 * Returns true while ECG samples should be sent. */
bool lp0_ecg_tick(lp0_dev_t *d);

/* Wake-up alarm: buzzes every 2 s for a minute, or until the phone says stop. Call every tick.
 * It lives in memory only: after a reset the phone must send it again, as it does with the clock. */
#define LP0_ALARM_LEN_MS 60000
#define LP0_ALARM_BUZZ_MS 2000
#define LP0_ALARM_LATE_S 600 /* clock jumped past it by more than this: drop it, do not ring at a wrong hour */
#define LP0_ALARM_AHEAD_S (8 * 86400u)
void lp0_alarm_tick(lp0_dev_t *d);
/* On the charger, but the battery does not fill: true after 30 minutes without a gain below 95 %.
 * The gauge is the only witness, so it cannot say why: hot, cold, metal between, pack not on right. */
typedef struct {
    bool was;
    uint8_t pct;
    uint32_t t0;
} lp0_charge_t;
#define LP0_CHARGE_WAIT_MS (30 * 60000u)
bool lp0_charge_stuck(lp0_charge_t *c, uint32_t now_ms, bool charging, uint8_t pct);
/* Sends a few log records per call, so a sync never blocks the sensors. Returns true while busy. */
bool lp0_log_pump(lp0_dev_t *d, int budget);
bool lp0_raw_pump(lp0_dev_t *d, int budget); /* the same for raw pages, in pieces */
