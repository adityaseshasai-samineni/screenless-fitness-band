/* SPDX-License-Identifier: Apache-2.0 */
#include "guard.h"
static const uint32_t limit[GUARD_N] = GUARD_LIMITS;

void guard_init(guard_t *g, uint32_t now)
{
    for (int i = 0; i < GUARD_N; i++)
        g->seen[i] = false;
    g->start = now;
}
void guard_beat(guard_t *g, int who, uint32_t now)
{
    if (who < 0 || who >= GUARD_N)
        return;
    g->last[who] = now;
    g->seen[who] = true; /* after last[]: guard_ok() may run in between */
}
bool guard_ok(const guard_t *g, uint32_t now)
{
    for (int i = 0; i < GUARD_N; i++) {
        bool seen = g->seen[i];
        uint32_t since = seen ? g->last[i] : g->start;
        int32_t age = (int32_t)(now - since); /* a beat newer than "now" (another thread, just before) is fine */
        if (age > (int32_t)(seen ? limit[i] : GUARD_BOOT_MS))
            return false;
    }
    return true;
}
