/* SPDX-License-Identifier: Apache-2.0 */
#include "haptic.h"

void haptic_init(haptic_t *h, void (*motor)(void *, int), void *ctx)
{
    *h = (haptic_t){.motor = motor, .ctx = ctx};
    motor(ctx, 0);
}

int haptic_request(haptic_t *h, uint32_t now, uint8_t effect)
{
    static const uint16_t MS[] = {200, 100, 300, 400};
    if (h->state != HAPTIC_IDLE)
        return -1;
    h->ms = MS[effect % 4];
    if (h->ms > HAPTIC_MAX_MS)
        h->ms = HAPTIC_MAX_MS;
    h->state = HAPTIC_WAIT;
    h->quiet = false;
    h->since = now;
    return 0;
}

void haptic_quiet_ack(haptic_t *h)
{
    if (h->state == HAPTIC_WAIT)
        h->quiet = true;
}

static int ramp(const haptic_t *h, uint32_t now)
{
    uint32_t t = now - h->since;
    int a = h->duty * HAPTIC_RAMP_START_PCT / 100;
    return t >= HAPTIC_RAMP_MS ? h->duty : a + (int)((h->duty - a) * t / HAPTIC_RAMP_MS);
}

static void drive(haptic_t *h, uint32_t now)
{
    int d = ramp(h, now);
    if (d != h->out) {
        h->out = (uint8_t)d;
        h->motor(h->ctx, d);
    }
}

static void stop(haptic_t *h, uint32_t now)
{
    h->motor(h->ctx, 0);
    h->state = HAPTIC_SETTLE;
    h->since = now;
}

void haptic_tick(haptic_t *h, uint32_t now, bool allowed, int supply_mv)
{
    switch (h->state) {
    case HAPTIC_WAIT:
        if (!allowed || now - h->since > HAPTIC_WAIT_MS || supply_mv < HAPTIC_LOCKOUT_MV) {
            h->state = HAPTIC_IDLE;
        } else if (h->quiet && !h->erasing) {
            h->state = HAPTIC_ON;
            h->since = now;
            int duty = supply_mv > HAPTIC_MOTOR_MV ? 100 * HAPTIC_MOTOR_MV / supply_mv : 100;
            if (duty > HAPTIC_MAX_DUTY)
                duty = HAPTIC_MAX_DUTY;
            if (supply_mv < HAPTIC_LOW_MV && duty > HAPTIC_LOW_DUTY)
                duty = HAPTIC_LOW_DUTY;
            h->duty = (uint8_t)duty;
            h->out = 0;
            drive(h, now);
        }
        break;
    case HAPTIC_ON:
        if (!allowed || now - h->since >= h->ms)
            stop(h, now);
        else
            drive(h, now);
        break;
    case HAPTIC_SETTLE:
        if (now - h->since >= HAPTIC_SETTLE_MS)
            h->state = HAPTIC_IDLE;
        break;
    default:
        break;
    }
}

bool haptic_erase_begin(haptic_t *h)
{
    if (h->state == HAPTIC_ON)
        return false;
    h->erasing++;
    return true;
}
void haptic_erase_end(haptic_t *h)
{
    if (h->erasing)
        h->erasing--;
}
