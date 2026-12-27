/* SPDX-License-Identifier: Apache-2.0
 * Front-end power and recovery: when the LED supply (BOOST_EN) may be on, stopping, and re-starting after a
 * fault. Portable, no OS calls: tested on the host against the chip model (test/test_front.c).
 *
 * The rule (band-hw/DESIGN.md): BOOST_EN high only while the ADPD is powered AND VBUS is absent. With VBUS the
 * boost passes VSYS = 5 V through to LED pins rated 3.6 V. */
#ifndef BAND_FRONT_H
#define BAND_FRONT_H
#include <stdbool.h>
#include <stdint.h>
#include "adpd4101.h"

/* TPS61299: internal soft start about 1.3 ms (datasheet 7.3.7), then the output ramp, which depends on the 32 uF at
 * VLED and the load. 10 ms is our ASSUMPTION; check it with a scope. */
#define FRONT_BOOST_MS 10
#define FRONT_SUPPLY_MS 5    /* after LOADSW1 is on: soft start 1.8 ms and the chip's power-up, ASSUMED */
#define FRONT_STUCK_MS 2000   /* LEDs powered and no light sample for this long: stop and re-start */
#define FRONT_HEALTHY_MS 60000 /* good for this long: the retry delays start from the beginning again */

typedef struct {
    adpd4101_t *chip;
    void (*boost)(bool on); /* BOOST_EN */
    /* the chip's supply (LOADSW1). NULL = always powered. Returns true once it is in the state asked for; asking is
     * all this does, it never waits. Switched off after a fault (a power cycle) */
    bool (*supply)(bool on);
    bool powered, hold; /* supply confirmed; hold = LEDs off for the vibration motor */
    bool boost_on, ready, stop_pending, vbus, want_ecg, want_color;
    uint8_t fails;
    uint32_t retry_at, ready_since, last_sample;
} front_t;

void front_init(front_t *f, adpd4101_t *chip, void (*boost)(bool)); /* LEDs off; the chip starts on the first tick */
void front_tick(front_t *f, uint32_t now, bool vbus);               /* every sensor loop, at least every 100 ms */
void front_sample(front_t *f, uint32_t now);                        /* a light sample arrived */
void front_fail(front_t *f, uint32_t now);                          /* a transfer failed: LEDs off, re-start later */
int front_ecg(front_t *f, uint32_t now, bool on);                   /* 0 or -1 (refused: on the dock, or fault) */
void front_color(front_t *f, uint32_t now, bool on);
int front_contact(front_t *f, uint32_t now);                        /* 1, 0, negative = cannot tell */
int front_learn_open(front_t *f);                                   /* on the dock only, LEDs unpowered */
/* stop the LEDs for the vibration motor. Returns true when they are off; refused (false) while an ECG runs */
bool front_hold(front_t *f, uint32_t now, bool hold);
static inline bool front_fault(const front_t *f) { return !f->ready; }
#endif
