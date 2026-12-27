/* SPDX-License-Identifier: Apache-2.0
 * Who may feed the watchdog. The board thread feeds it only while every thread has reported in lately; if one hangs,
 * the feeding stops and the chip resets (LED supply and motor off: both pins have pull-downs on the board). */
#ifndef BAND_GUARD_H
#define BAND_GUARD_H
#include <stdbool.h>
#include <stdint.h>
enum { GUARD_BOARD, GUARD_SENSOR, GUARD_MAIN, GUARD_N };
#define GUARD_WDT_MS 8000    /* watchdog period */
#define GUARD_BOOT_MS 60000  /* every thread must have reported once by then (store_init reads the logs first) */
/* longest silence allowed, ms. Main: a 64 KB flash erase is 2 s worst (W25Q128JW), a few may follow each other */
#define GUARD_LIMITS {2000, 10000, 20000}
typedef struct {
    volatile uint32_t last[GUARD_N], start;
    volatile bool seen[GUARD_N];
} guard_t;
void guard_init(guard_t *g, uint32_t now);
void guard_beat(guard_t *g, int who, uint32_t now);
bool guard_ok(const guard_t *g, uint32_t now); /* true: feed the watchdog */
#endif
