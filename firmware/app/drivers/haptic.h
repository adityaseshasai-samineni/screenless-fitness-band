/* SPDX-License-Identifier: Apache-2.0
 * The vibration motor and what it must not coincide with: LED pulses (the front end is stopped first) and flash
 * erase. Plain C; the caller serialises the calls. */
#ifndef BAND_HAPTIC_H
#define BAND_HAPTIC_H
#include <stdbool.h>
#include <stdint.h>

#define HAPTIC_MAX_MS 400    /* one buzz, never longer */
#define HAPTIC_SETTLE_MS 100 /* the optics stay off this long after it */
#define HAPTIC_WAIT_MS 2500  /* the longest wait for the optics and the flash; then the buzz is dropped */
#ifndef HAPTIC_MAX_DUTY
#define HAPTIC_MAX_DUTY 60   /* percent, PWM; a cold or old cell must not see motor + radio at full current
                              * (band-hw/sim/SIM_REPORT.md 5b). Version B sets 50 */
#endif
#define HAPTIC_RAMP_MS 60         /* soft start: from HAPTIC_RAMP_START_PCT of the duty up to all of it */
#define HAPTIC_RAMP_START_PCT 50
#define HAPTIC_LOW_MV 3650        /* below this battery voltage: at most HAPTIC_LOW_DUTY */
#define HAPTIC_LOW_DUTY 50
#define HAPTIC_LOCKOUT_MV 3500    /* below this: no buzz at all */
#define HAPTIC_MOTOR_MV 3600 /* above this supply the duty is reduced (band-hw/DESIGN.md, ERM) */

typedef enum { HAPTIC_IDLE, HAPTIC_WAIT, HAPTIC_ON, HAPTIC_SETTLE } haptic_state_t;
typedef struct {
    void (*motor)(void *ctx, int duty_pct); /* 0 = off */
    void *ctx;
    haptic_state_t state;
    bool quiet;        /* the front end has confirmed: LEDs off */
    int erasing;
    uint16_t ms;
    uint8_t duty, out; /* percent: the target of this buzz, and what the motor gets now */
    uint32_t since;
} haptic_t;

void haptic_init(haptic_t *h, void (*motor)(void *, int), void *ctx);
int haptic_request(haptic_t *h, uint32_t now, uint8_t effect); /* 0 accepted, -1 busy */
void haptic_quiet_ack(haptic_t *h);
void haptic_tick(haptic_t *h, uint32_t now, bool allowed, int supply_mv); /* !allowed = fault: off at once */
static inline bool haptic_wants_quiet(const haptic_t *h) { return h->state != HAPTIC_IDLE; }
bool haptic_erase_begin(haptic_t *h); /* false = the motor runs: try again */
void haptic_erase_end(haptic_t *h);
#endif
