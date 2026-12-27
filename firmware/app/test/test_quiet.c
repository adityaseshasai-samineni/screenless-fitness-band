/* SPDX-License-Identifier: Apache-2.0
 * src/quiet.h: whatever moment something noisy is asked for, it runs clear of every measurement burst. */
#include "quiet.h"
#include <stdio.h>
int main(void)
{
    int all = 0, bad = 0;
    static const uint32_t PERIOD[] = {1000000 / 256, 1000000 / 64, 1000000 / 32}, EDGE[] = {5000, 0xFFFFF000u};
    for (int p = 0; p < 3; p++)
        for (int e = 0; e < 2; e++)
            for (uint32_t t = 0; t < 3 * PERIOD[p]; t += 7) {
                uint32_t T = PERIOD[p], w = quiet_wait_us(EDGE[e] + t, EDGE[e], T, QUIET_FLASH_US);
                uint32_t from = (t + w) % T, to = from + QUIET_FLASH_US; /* burst: the last QUIET_BUSY_US of a period */
                all += 2;
                bad += to > T - QUIET_BUSY_US;
                bad += w > T + QUIET_SETTLE_US;
            }
    all += 2;
    bad += quiet_wait_us(500000, 1, 31250, 1000) != 0; /* the front end is off */
    bad += quiet_wait_us(500, 1, 0, 1000) != 0;
    printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
