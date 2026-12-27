/* SPDX-License-Identifier: Apache-2.0
 * TI TMP117, one-shot conversions with 8 averages every TMP117_PERIOD_MS, in shutdown between them.
 * Plain C, never blocks longer than the 2 ms of its reset. "p.N" = PDF page of datasheets/tmp117/tmp117.pdf. */
#ifndef BAND_TMP117_H
#define BAND_TMP117_H
#include "bus.h"
#include <stdbool.h>

#define TMP117_ADDR 0x48
#define TMP117_PERIOD_MS 10000
#define TMP117_WAIT_MS 150   /* 8 x 15.5 ms typical, 8 x 17.5 = 140 ms worst (p.6) */
#define TMP117_GIVE_UP_MS 500
#define TMP117_STALE_MS 25000 /* a reading older than this is no reading */

typedef struct {
    band_bus_t bus;
    bool busy, have;
    uint32_t started, at; /* conversion start; time of the last good reading */
    int16_t c100;
} tmp117_t;

int tmp117_init(tmp117_t *d, uint32_t now);
int tmp117_tick(tmp117_t *d, uint32_t now); /* starts and collects conversions; DRV_ error = no value any more */
bool tmp117_get(const tmp117_t *d, uint32_t now, int16_t *c100);
#endif
