/* SPDX-License-Identifier: Apache-2.0 */
#include "band.h"
#include <math.h>
#include <string.h>

/* the same band-pass as lib/hr/hr.c (scipy butter(2,[0.5,4],fs=32)), for the gate only */
static const float SOS[2][5] = {
    {0.0783487803f, 0.156697561f, 0.0783487803f, -1.07722292f, 0.433237474f},
    {1.0f, -2.0f, 1.0f, -1.86769878f, 0.878637812f},
};
static float bandpass(float st[2][2], float x)
{
    for (int k = 0; k < 2; k++) {
        const float *c = SOS[k];
        float y = c[0] * x + st[k][0];
        st[k][0] = c[1] * x - c[3] * y + st[k][1];
        st[k][1] = c[2] * x - c[4] * y;
        x = y;
    }
    return x;
}

static void optical_stop(band_t *b)
{
    b->running = false;
    b->hr_ok = b->low_signal = b->prev_pass = false;
    b->worn = false;
    b->still_fail = 0;
    memset(&b->win, 0, sizeof b->win);
    b->rmssd_ms = 0;
    lp0_hrv_restart(&b->hrv);
}

void band_init(band_t *b, int conf_min_pct)
{
    memset(b, 0, sizeof *b);
    b->conf_min_pct = conf_min_pct;
    b->acc[2] = 1.0f;
    hr_init(&b->hr);
    lp0_sleep_reset(&b->sleep);
}

static float periodicity(const band_t *b, float bpm)
{
    int mid = (int)lroundf(60.0f * HR_FS / bpm);
    float best = -1.0f;
    for (int l = mid - 1; l <= mid + 1; l++) {
        float s = 0, x2 = 1e-20f, y2 = 1e-20f;
        for (int i = 0; i + l < HR_WIN; i++) {
            float x = b->ring[(b->rn + i) % HR_WIN], y = b->ring[(b->rn + i + l) % HR_WIN];
            s += x * y;
            x2 += x * x;
            y2 += y * y;
        }
        float r = s / sqrtf(x2 * y2);
        if (r > best)
            best = r;
    }
    return best;
}

static bool contact_gate(band_t *b)
{
    float e = 0;
    for (int i = 0; i < HR_WIN; i++)
        e += b->ring[i] * b->ring[i];
    if (!(b->dc >= BAND_GATE_MIN_DC))
        return false;
    float pi = sqrtf(e / HR_WIN) / b->dc;
    if (pi < BAND_GATE_MIN_PI || pi > BAND_GATE_MAX_PI)
        return false;
    if (b->worn && (b->dc > b->worn_dc * BAND_WORN_DC_RANGE || b->dc < b->worn_dc / BAND_WORN_DC_RANGE))
        b->worn = false;
    if (b->win.gate >= BAND_GATE_STILL) { /* moving, see band.h */
        b->still_fail = 0; /* only still windows in a row speak against it */
        return b->worn;
    }
    bool pass = periodicity(b, b->win.hr) >= BAND_GATE_MIN_PERIOD;
    if (!pass && b->still_fail < 255 && ++b->still_fail >= BAND_WORN_DROP)
        b->worn = false;
    if (pass) {
        b->still_fail = 0;
        if (b->prev_pass) {
            b->worn = true;
            b->worn_dc = b->dc;
        }
    }
    return pass;
}

static void window(band_t *b, bool has_dc)
{
    bool conf_ok = b->win.conf * 100.0f >= (float)b->conf_min_pct;
    if (has_dc) { /* two windows in a row */
        bool pass = contact_gate(b);
        b->hr_ok = conf_ok && pass && b->prev_pass;
        b->prev_pass = conf_ok && pass;
        b->low_signal = !pass;
    } else {
        b->hr_ok = conf_ok;
        b->low_signal = false;
    }
    b->min_n++;
    b->min_conf_sum += b->win.conf;
    if (b->hr_ok) {
        b->min_ok++;
        b->min_hr_sum += b->win.hr;
    }
}

static void optical(band_t *b, const band_in_t *in, unsigned *out)
{
    bool has_dc = in->flags & BAND_DC;
    float x = in->light;
    float c[HR_NCH];
    for (int k = 0; k < HR_NCH; k++)
        c[k] = in->flags & BAND_TWO ? in->light2[k & 1] : x;
    if (!b->running) { /* first sample, or first after charging / LEDs off: no old history */
        hr_init(&b->hr);
        b->running = true;
        b->base = has_dc ? x : 0.0f;
        b->epoch = in->epoch;
        b->last = x - b->base;
        for (int k = 0; k < HR_NCH; k++)
            b->base2[k] = has_dc ? c[k] : 0.0f;
        b->dc = x;
        b->rn = 0;
        memset(b->bp, 0, sizeof b->bp);
        memset(b->ring, 0, sizeof b->ring);
    } else if (in->epoch != b->epoch) {
        b->epoch = in->epoch;
        if (has_dc) { /* carry on from where the old setting stopped: no step into the filters */
            b->base = x - b->last;
            for (int k = 0; k < HR_NCH; k++)
                b->base2[k] = c[k] - b->last2[k];
        }
        b->dc = x;
        lp0_hrv_restart(&b->hrv);
    }
    float v = x - b->base;
    b->last = v;
    for (int k = 0; k < HR_NCH; k++)
        b->last2[k] = c[k] -= b->base2[k];
    b->dc += (x - b->dc) / 64.0f;
    b->ring[b->rn++ % HR_WIN] = bandpass(b->bp, v);
    hr_out_t o;
    if (hr_process_sample(&b->hr, c, b->acc, &o)) {
        b->win = o;
        window(b, has_dc);
        *out |= BAND_OUT_WINDOW;
    }
    /* HRV reads the raw light (it falls with more blood); its reference rate is our heart rate when accepted */
    if (lp0_hrv_push(&b->hrv, x, b->motion.activity <= BAND_MOVING_G, b->hr_ok ? b->win.hr : 0.0f)) {
        b->rmssd_ms = (uint16_t)lroundf(b->hrv.rmssd);
        *out |= BAND_OUT_HRV;
    }
}

unsigned band_push(band_t *b, const band_in_t *in)
{
    unsigned out = 0;
    b->flags_in = in->flags;
    b->n++;
    uint32_t gap = b->have_t ? in->t_ms - b->last_t : 0;
    b->last_t = in->t_ms;
    b->have_t = true;
    bool lost = (in->flags & BAND_LOST) || gap > BAND_GAP_MS;
    if (gap > BAND_RESTART_MS)
        optical_stop(b);
    if (lost)
        lp0_hrv_restart(&b->hrv); /* a gap would count as one long beat */
    if (in->flags & BAND_ACC) {
        memcpy(b->acc, in->acc, sizeof b->acc);
        lp0_motion_push(&b->motion, in->acc[0], in->acc[1], in->acc[2]);
    }
    if (in->flags & (BAND_CHARGING | BAND_OFF))
        optical_stop(b);
    else if (in->flags & BAND_LIGHT)
        optical(b, in, &out);
    if (in->flags & BAND_CHARGING)
        lp0_sleep_reset(&b->sleep);
    else if (in->flags & BAND_ACC)
        lp0_sleep_push(&b->sleep, b->acc, b->hr_ok);
    if (b->n >= BAND_MINUTE_FIRST + BAND_MINUTE_LEN && (b->n - BAND_MINUTE_FIRST) % BAND_MINUTE_LEN == 0) {
        lp0_vitals_t v;
        band_vitals(b, &v);
        uint32_t steps = b->motion.steps - b->min_steps0;
        b->minute = (lp0_log_record_t){
            .hr_x10 = b->min_ok ? (uint16_t)(10.0f * b->min_hr_sum / b->min_ok + 0.5f) : 0,
            .rmssd_ms = b->rmssd_ms,
            .temp_c100 = b->temp_c100,
            .steps = (uint16_t)(steps > 0xFFFF ? 0xFFFF : steps),
            .confidence = b->min_n ? (uint8_t)(100.0f * b->min_conf_sum / b->min_n + 0.5f) : 0,
            .flags = v.flags,
        };
        b->minute_ok = b->min_ok;
        b->min_steps0 = b->motion.steps;
        b->min_hr_sum = b->min_conf_sum = 0;
        b->min_ok = b->min_n = 0;
        out |= BAND_OUT_MINUTE;
    }
    if (b->n % LP0_PPG_HZ == 0)
        out |= BAND_OUT_SECOND;
    return out;
}

void band_ecg_start(band_t *b)
{
    memset(&b->ecg, 0, sizeof b->ecg);
}

int band_ecg(band_t *b, const int16_t *uv, int n)
{
    int beats = 0;
    for (int i = 0; i < n; i++)
        beats += lp0_ecg_push(&b->ecg, uv[i] / 1000.0f);
    return beats;
}

void band_vitals(const band_t *b, lp0_vitals_t *v)
{
    bool off = b->flags_in & (BAND_CHARGING | BAND_OFF);
    memset(v, 0, sizeof *v);
    v->hr_x10 = b->hr_ok ? (uint16_t)(10.0f * b->win.hr + 0.5f) : 0;
    v->rmssd_ms = b->rmssd_ms;
    v->temp_c100 = b->temp_c100;
    v->steps = b->motion.steps;
    v->confidence = (uint8_t)(100.0f * b->win.conf + 0.5f);
    v->flags = (uint8_t)((b->flags_in & BAND_CHARGING ? LP0_FLAG_CHARGING : 0) | (b->hr_ok ? LP0_FLAG_WORN : 0) |
                         (b->motion.activity > BAND_MOVING_G ? LP0_FLAG_MOVING : 0) |
                         (b->flags_in & BAND_SIM ? LP0_FLAG_SIMULATED : 0) |
                         (b->sleep.asleep && !(b->flags_in & BAND_CHARGING) ? LP0_FLAG_ASLEEP : 0) |
                         (b->low_signal && !off ? LP0_FLAG_LOW_SIGNAL : 0));
}
