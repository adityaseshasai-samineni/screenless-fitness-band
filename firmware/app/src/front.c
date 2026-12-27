/* SPDX-License-Identifier: Apache-2.0 */
#include "front.h"

static void power(front_t *f, bool on) {
    f->boost_on = on;
    f->boost(on);
}

void front_init(front_t *f, adpd4101_t *chip, void (*boost)(bool)) {
    *f = (front_t){.chip = chip, .boost = boost};
    power(f, false);
}

void front_fail(front_t *f, uint32_t now) {
    static const uint16_t WAIT_S[] = {1, 5, 30, 60};
    power(f, false); /* first: this does not depend on the bus that may have failed */
    f->ready = false;
    f->retry_at = now + 1000u * WAIT_S[f->fails < 3 ? f->fails : 3];
    if (f->fails < 255)
        f->fails++;
    f->stop_pending = adpd4101_run(f->chip, ADPD_STOP) != 0; /* retried every tick until it succeeds */
    if (f->supply) { /* unpowered is stopped */
        f->supply(false);
        f->powered = f->stop_pending = false;
    }
}

static void apply(front_t *f, uint32_t now) {
    adpd4101_mode_t m = f->vbus || f->hold || !f->ready ? ADPD_STOP : f->want_ecg ? ADPD_PPG_ECG : f->want_color ? ADPD_COLOR : ADPD_PPG;
    if (m == ADPD_STOP) {
        power(f, false);
        if (f->stop_pending || f->chip->mode != ADPD_STOP)
            f->stop_pending = adpd4101_run(f->chip, ADPD_STOP) != 0;
        return;
    }
    if (!f->boost_on) {
        power(f, true);
        f->chip->bus.sleep_ms(f->chip->bus.ctx, FRONT_BOOST_MS);
        f->last_sample = now + FRONT_BOOST_MS;
    }
    if (f->chip->mode != m && adpd4101_run(f->chip, m))
        front_fail(f, now);
}

void front_tick(front_t *f, uint32_t now, bool vbus) {
    f->vbus = vbus;
    if (vbus) {
        power(f, false); /* before anything that takes the bus */
        f->want_ecg = false;
    }
    if (f->ready && f->chip->failed)
        front_fail(f, now);
    if (f->stop_pending)
        f->stop_pending = adpd4101_run(f->chip, ADPD_STOP) != 0;
    bool due = !f->ready && (int32_t)(now - f->retry_at) >= 0;
    if (due && f->supply && !f->powered) {
        power(f, false);
        if (!f->supply(true))
            due = false; /* waiting is not a failure; a dead PMIC leaves the front end "not ready" */
        else {
            f->powered = true;
            f->chip->bus.sleep_ms(f->chip->bus.ctx, FRONT_SUPPLY_MS);
        }
    }
    if (due) {
        power(f, false);
        if (adpd4101_init(f->chip)) {
            front_fail(f, now);
        } else {
            f->ready = true;
            f->stop_pending = false;
            f->ready_since = now;
        }
    }
    if (f->ready && f->fails && (int32_t)(now - f->ready_since) >= FRONT_HEALTHY_MS)
        f->fails = 0;
    if (f->ready && f->boost_on && (int32_t)(now - f->last_sample) > FRONT_STUCK_MS)
        front_fail(f, now);
    apply(f, now);
}

void front_sample(front_t *f, uint32_t now) { f->last_sample = now; }

int front_ecg(front_t *f, uint32_t now, bool on) {
    if (on && (f->vbus || !f->ready))
        return -1;
    f->want_ecg = on;
    apply(f, now);
    return on && !f->ready ? -1 : 0;
}

void front_color(front_t *f, uint32_t now, bool on) {
    if (on != f->want_color) {
        f->want_color = on;
        apply(f, now);
    }
}

bool front_hold(front_t *f, uint32_t now, bool hold) {
    f->hold = hold && !f->want_ecg;
    apply(f, now);
    return f->hold && !f->boost_on;
}

int front_contact(front_t *f, uint32_t now) {
    if (f->vbus || !f->ready || !f->boost_on)
        return ADPD_NONE;
    int c = adpd4101_contact(f->chip);
    if (f->chip->failed)
        front_fail(f, now);
    return c;
}

int front_learn_open(front_t *f) {
    if (!f->vbus || !f->ready)
        return -1;
    power(f, false); /* the short look writes LED currents into the chip; with no supply no LED can light */
    int e = adpd4101_learn_open(f->chip);
    if (f->chip->failed)
        e = -1; /* the next tick re-starts it */
    return e;
}
