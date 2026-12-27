/* SPDX-License-Identifier: Apache-2.0 */
#include <stdio.h>
#include <stdlib.h>
#include "guard.h"
static int n;
#define CHECK(c) do { n++; if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); exit(1); } } while (0)
static const uint32_t lim[GUARD_N] = GUARD_LIMITS;
int main(void)
{
    const uint32_t t0s[] = {0, 12345, 0xFFFFFFFFu - 30000, 0x7FFFFFFFu - 5000}; /* the clock wraps after 49.7 days */
    for (unsigned k = 0; k < sizeof t0s / sizeof *t0s; k++) {
        uint32_t t0 = t0s[k];
        guard_t g;
        guard_init(&g, t0);
        for (uint32_t t = 0; t <= GUARD_BOOT_MS; t += 1000) CHECK(guard_ok(&g, t0 + t));
        CHECK(!guard_ok(&g, t0 + GUARD_BOOT_MS + 1)); /* a boot that hangs */
        for (int miss = -1; miss < GUARD_N; miss++) { /* one thread stops at 100 s, the others go on */
            guard_init(&g, t0);
            uint32_t stop = 100000, bad = 0;
            for (uint32_t t = 0; t < 200000; t += 31) {
                for (int i = 0; i < GUARD_N; i++)
                    if (i != miss || t < stop) guard_beat(&g, i, t0 + t);
                if (!guard_ok(&g, t0 + t) && !bad) bad = t;
                CHECK(!bad || !guard_ok(&g, t0 + t)); /* never fed again */
            }
            if (miss < 0) CHECK(!bad);
            else CHECK(bad > stop - 32 + lim[miss] && bad < stop + lim[miss] + 63);
        }
        guard_init(&g, t0); /* a beat a moment newer than the time the feeder read */
        for (int i = 0; i < GUARD_N; i++) guard_beat(&g, i, t0 + 5);
        CHECK(guard_ok(&g, t0 + 4));
        guard_beat(&g, -1, t0), guard_beat(&g, GUARD_N, t0);
        CHECK(guard_ok(&g, t0 + 4));
    }
    /* one missed pass must not reset: the watchdog outlasts the board thread's own limit */
    CHECK(GUARD_WDT_MS > lim[GUARD_BOARD] * 2);
    printf("%d checks\n", n);
    return 0;
}
