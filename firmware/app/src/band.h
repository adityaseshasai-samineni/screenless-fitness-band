/* SPDX-License-Identifier: Apache-2.0
 * DIY Band fusion engine: takes time-stamped samples, gives heart rate, HRV, steps, sleep, ECG beats and the
 * minute record. Portable C, no OS calls, no malloc: the same code runs on the band and in the host tests. */
#ifndef BAND_H
#define BAND_H
#include <stdbool.h>
#include <stdint.h>
#include "hr.h"
#include "lp0_core.h"
#include "lp0_health.h"

/* band_in_t.flags */
#define BAND_LIGHT    1   /* .light holds a new sample */
#define BAND_DC       2   /* .light is raw light with its DC level (the sensor); a recorded AC-only stream does not set this */
#define BAND_ACC      4   /* .acc holds a new sample, g */
#define BAND_LOST     8   /* samples were lost before this one */
#define BAND_CHARGING 16
#define BAND_OFF      32  /* LEDs off or sensor fault: nothing optical is valid */
#define BAND_SIM      64  /* made-up or recorded signals */
#define BAND_TWO      128 /* .light2 is filled; without it both channels of hr.c get .light */

typedef struct {
    uint32_t t_ms;
    float light;          /* green, all photodiodes; falls with more blood */
    float light2[2];      /* the two photodiode channels, with BAND_TWO. hr.c uses the better one per moment */
    float acc[3];
    uint16_t epoch;       /* changes with every change of the light configuration */
    uint16_t flags;
} band_in_t;

/* band_push() returns these bits */
#define BAND_OUT_WINDOW 1 /* a 2 s heart-rate window: see .win and .hr_ok */
#define BAND_OUT_HRV    2 /* a minute of HRV is finished: see .hrv */
#define BAND_OUT_MINUTE 4 /* a minute record is due: see band_minute() */
#define BAND_OUT_SECOND 8 /* once a second: send vitals */

#define BAND_MINUTE_FIRST 192  /* a minute record covers 30 heart-rate windows; the first window ends at sample 256 */
#define BAND_MINUTE_LEN   1920

/* contact / perfusion gate, only for BAND_DC light (hr.c alone reports confidence >= 0.5 on pure noise) */
#define BAND_GATE_MIN_DC     3000.0f  /* normalised counts: current transfer ratio about 0.0004 uA/mA */
#define BAND_GATE_MIN_PI     0.0003f  /* band-passed RMS over DC */
#define BAND_GATE_MAX_PI     0.2f
#define BAND_GATE_MIN_PERIOD 0.45f    /* autocorrelation at the reported beat length, while still */
#define BAND_GATE_STILL      0.5f     /* hr_out_t.gate below this = still */
/* While moving, the band-passed light is full of motion artefact, so periodicity says little. A moving window counts only
 * if the band is known to be worn. "Worn" starts with two still, periodic windows and has no time limit: exercise can
 * last hours without a still wrist. It ends with the evidence that the band came off: the light level leaves its range,
 * perfusion leaves its range at rest, or BAND_WORN_DROP still windows in a row without a periodic pulse. */
#define BAND_WORN_DC_RANGE   2.0f     /* level may change by this factor either way */
#define BAND_WORN_DROP       3        /* this many still windows in a row without a periodic pulse: not worn any more */
#define BAND_GAP_MS          47       /* 1.5 sample periods: more between two samples = some were lost */
#define BAND_RESTART_MS      1000     /* a longer gap: hr.c starts again, its history is stale */
#define BAND_MOVING_G        0.06f    /* lp0_motion activity above this = moving */

typedef struct {
    hr_t hr;
    lp0_hrv_t hrv;
    lp0_sleep_t sleep;
    lp0_motion_t motion;
    lp0_ecg_t ecg;
    int conf_min_pct;

    bool running;         /* hr.c holds history that belongs to the present signal */
    float base, last;     /* light - base goes to the gate */
    float base2[HR_NCH], last2[HR_NCH]; /* the same per channel, for hr.c */
    uint16_t epoch;
    uint32_t n;           /* samples since start: 32 a second */
    float acc[3];

    float bp[2][2], ring[HR_WIN], dc;  /* gate: band-passed light and its level */
    uint32_t rn;
    bool prev_pass;
    bool worn;            /* shown to be on a wrist, see BAND_WORN_DROP */
    float worn_dc;
    uint8_t still_fail;
    uint32_t last_t;
    bool have_t;

    hr_out_t win;         /* latest window */
    bool hr_ok;           /* the latest window passed confidence and gate */
    bool low_signal;      /* light present but the gate refused it */
    uint16_t flags_in;
    uint16_t rmssd_ms;
    int16_t temp_c100;    /* set by the caller */

    float min_hr_sum, min_conf_sum;
    uint8_t min_ok, min_n;
    uint32_t min_steps0;
    lp0_log_record_t minute;  /* filled when BAND_OUT_MINUTE; .time is left to the caller */
    uint8_t minute_ok;        /* accepted windows in that minute */
} band_t;

void band_init(band_t *b, int conf_min_pct);
unsigned band_push(band_t *b, const band_in_t *in);
/* ECG samples in microvolts at LP0_ECG_HZ. Returns the number of beats found in this block; b->ecg.hr is the rate */
int band_ecg(band_t *b, const int16_t *uv, int n);
void band_ecg_start(band_t *b);
/* fills everything but .time and .battery_pct, and the SENSOR_FAULT / NOT_CHARGING flags */
void band_vitals(const band_t *b, lp0_vitals_t *v);
#endif
