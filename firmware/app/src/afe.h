/* SPDX-License-Identifier: Apache-2.0
 * Front end: the recorded stream (default) or the ADPD4101 on I2C (CONFIG_BAND_AFE_ADPD4101). */
#ifndef BAND_AFE_H
#define BAND_AFE_H
#include <stdbool.h>
#include <stdint.h>
#define AFE_ECG_MAX 16
typedef struct {
    uint32_t t_ms;
    float light, light2[2], acc[3]; /* light = sum; light2 = the two photodiode channels, with BAND_TWO */
    uint16_t epoch, flags; /* BAND_LIGHT, BAND_TWO, BAND_DC, BAND_ACC, BAND_SIM */
    uint32_t color[3];     /* green, red, infrared: raw counts */
    bool has_color;
    uint8_t n_ecg;
    int16_t ecg[AFE_ECG_MAX]; /* microvolts at 256 Hz */
    float ref;             /* recorded stream only: reference HR of the window this sample completes, else NAN */
    int err;               /* sensor fault */
    bool new_stream, end;  /* recorded stream only: restarted / finished */
} afe_sample_t;
int afe_init(void);
void afe_next(afe_sample_t *s); /* blocks until the next sample is due (at most 100 ms) */
bool afe_tick(bool vbus);       /* every sample, sensor thread: LED supply, stop, recovery. true = sensor fault */
int afe_ecg(bool on);
void afe_color(bool on);
uint32_t afe_quiet_us(uint32_t need); /* wait this long, then `need` us are free of measurements (quiet.h) */
int afe_contact(void);          /* 1 yes, 0 no, negative = cannot tell */
#endif
