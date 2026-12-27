/* SPDX-License-Identifier: Apache-2.0
 * Bosch BMI270, accelerometer only, low-power mode, read through its FIFO. Plain C, no OS calls.
 * "p.N" = PDF page of datasheets/bmi270/bst-bmi270-ds000.pdf. Never run on silicon.
 *
 * 100 Hz, no on-chip averaging, +-8 g. In low-power mode (acc_filter_perf = 0, adv_power_save = 1, p.29) the chip
 * samples in bursts; about 3 frames arrive per 31.25 ms and the caller takes their mean.
 * The configuration blob is Bosch's (BSD/Apache, from the Zephyr tree): the caller hands it in, so this file
 * contains none of it. */
#ifndef BAND_BMI270_H
#define BAND_BMI270_H
#include "bus.h"
#include <stdbool.h>

#define BMI270_ADDR 0x68
#define BMI270_LSB_PER_G 4096.0f /* +-8 g */
#define BMI270_MAX_FRAMES 32     /* in one read; more waiting = stale, thrown away */

typedef struct {
    band_bus_t bus;
    const uint8_t *cfg; /* Bosch configuration file */
    size_t cfg_len;     /* even */
    /* out[i] = +-chip[|axis[i]| - 1]; e.g. {2, 1, -3}: out x = chip y, out y = chip x, out z = -chip z */
    int8_t axis[3];
} bmi270_t;

int bmi270_init(bmi270_t *d); /* chip id, soft reset, configuration load, accelerometer and FIFO. About 30 ms */
/* adds the frames waiting in the FIFO to sum (g, mapped axes); returns how many, or a DRV_ error */
int bmi270_read(bmi270_t *d, float sum[3]);
#endif
