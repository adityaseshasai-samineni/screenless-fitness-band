/* SPDX-License-Identifier: Apache-2.0
 * When may something noisy (a flash program) start? The front end measures in a short burst at the END of every
 * period: `edge` is its last data-ready time, so the next burst ends at edge + period and starts `busy` before that.
 * All times in microseconds, 32-bit and allowed to wrap. Plain C, tested by test/test_quiet.c. */
#ifndef BAND_QUIET_H
#define BAND_QUIET_H
#include <stdint.h>

#define QUIET_BUSY_US 1000   /* longest burst (ECG + lead-off + light, or float mode) plus margin */
#define QUIET_FLASH_US 1000  /* one 256-byte program: 0.8 ms typical (W25Q128JW p.65); the 3 ms maximum is not covered */
#define QUIET_SETTLE_US 100  /* after the edge */

/* how long to wait before starting something that takes `need`; 0 = now. Never more than one period + settle.
 * No edge for 100 ms: the front end does not measure, so no reason to wait. */
static inline uint32_t quiet_wait_us(uint32_t now, uint32_t edge, uint32_t period, uint32_t need)
{
    uint32_t age = now - edge;
    if (!period || age > 100000u)
        return 0;
    uint32_t phase = age % period;
    if (phase + need + QUIET_BUSY_US <= period)
        return 0;
    return period - phase + QUIET_SETTLE_US;
}
#endif
