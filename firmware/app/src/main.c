/* SPDX-License-Identifier: Apache-2.0
 * DIY Band firmware. Two threads:
 *   sensor thread      reads the front end at 32 Hz (recorded stream, or the ADPD4101), looks after it (front.c), and puts
 *                      every sample into a queue that holds 4 s;
 *   main (processing)  runs the fusion engine (band.c), the logs, loop0's protocol and Bluetooth. A slow flash
 *                      erase only makes the queue fill; the sensor thread never waits for it.
 * Parts follow loop0 firmware/app/src/main.c, Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0.
 * CHANGED for the DIY Band (2026-12). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "afe.h"
#include "band.h"
#include "ble.h"
#include "hw.h"
#include "store.h"

struct msg {
    afe_sample_t s;
    bool charging, leds, fault;
};
#define QUEUE_LEN 128 /* 4 s at 32 Hz */
K_MSGQ_DEFINE(queue, sizeof(struct msg), QUEUE_LEN, 4);
static atomic_t dropped;

/* ------------------------------------------------------------------ sensor thread */
static void sensor(void *a, void *b, void *c)
{
    ARG_UNUSED(a), ARG_UNUSED(b), ARG_UNUSED(c);
    static struct msg m;
    bool was_fault = false;
    unsigned parts_was = 0;
    bool lost = false;
    if (afe_init())
        printk("front end: no bus or pins\n");
    for (;;) {
        hw_alive(GUARD_SENSOR);
        /* LED supply, stop on the dock, and recovery from a fault, before anything else */
        bool vbus = hw_vbus_present();
        bool fault = afe_tick(vbus);
        if (fault != was_fault) {
            printk("front end %s\n", fault ? "not working: LEDs off, will try again" : "working");
            was_fault = fault;
        }
        afe_next(&m.s);
        m.charging = vbus;
        m.leds = !hw_leds_blocked() && !fault;
        unsigned parts = hw_faults();
        if (parts != parts_was) {
            printk("parts not answering or not right: 0x%02x\n", parts);
            parts_was = parts;
        }
        m.fault = fault || parts;
        if (lost)
            m.s.flags |= BAND_LOST;
        /* the end of a recording must not be dropped */
        lost = k_msgq_put(&queue, &m, m.s.end || m.s.new_stream ? K_FOREVER : K_NO_WAIT) != 0;
        if (lost)
            atomic_inc(&dropped);
        if (m.s.end)
            return;
    }
}
K_THREAD_STACK_DEFINE(sensor_stack, 4096); /* init, clock trim, recovery, printk. Not measured: see README */
static struct k_thread sensor_thread;

/* ------------------------------------------------------------------ device callbacks for loop0's protocol */
static band_t band;              /* ~80 KB: hr.c, HRV, ... */
static lp0_dev_t dev;
static lp0_safety_t safety;      /* ECG time limit and charger */
static lp0_charge_t charge;
static K_MUTEX_DEFINE(lock);     /* dev, the logs */
static uint32_t t0;              /* unix time at boot, 0 = not set */

static int do_contact(lp0_dev_t *d) { ARG_UNUSED(d); return afe_contact(); }
static int do_haptic(lp0_dev_t *d, uint8_t effect) { ARG_UNUSED(d); return hw_haptic(effect); }
static int do_ecg(lp0_dev_t *d, bool on)
{
    ARG_UNUSED(d);
    if (on)
        band_ecg_start(&band);
    return afe_ecg(on);
}
static void do_time(lp0_dev_t *d, uint32_t u, int16_t tz)
{
    ARG_UNUSED(tz);
    t0 = u - k_uptime_get_32() / 1000;
    if (d->raw)
        d->raw->epoch = t0;
}

/* ------------------------------------------------------------------ console summary */
#define SUM_MINUTES 16
struct acc {
    int nwin, nacc, n_ref, n_acc_ref, minutes;
    double err_all, err_acc;
    uint32_t log_first;
    uint8_t n_ok[SUM_MINUTES];
};

static void print_summary(const struct acc *a)
{
    printk("\n===== STREAM SUMMARY =====\n");
    printk("windows: %d, reported (conf>=%d%%): %d (%d%%), rejected: %d\n", a->nwin, CONFIG_BAND_CONF_THRESH_PCT,
           a->nacc, a->nwin ? 100 * a->nacc / a->nwin : 0, a->nwin - a->nacc);
    printk("MAE vs chest-ECG ref: all windows %.2f bpm (n=%d), reported only %.2f bpm (n=%d)\n",
           a->n_ref ? a->err_all / a->n_ref : 0.0, a->n_ref, a->n_acc_ref ? a->err_acc / a->n_acc_ref : 0.0,
           a->n_acc_ref);
    printk("flash minute log (%d records, %ld samples dropped):\n min  hr   conf ok/30\n", a->minutes,
           (long)atomic_get(&dropped));
    for (int m = a->minutes > SUM_MINUTES ? a->minutes - SUM_MINUTES : 0; m < a->minutes; m++) {
        lp0_log_record_t r;
        if (dev.log && !lp0_log_get(dev.log, a->log_first + m, &r))
            printk("  %2d  %5.1f  %3d%%  %2d\n", m, r.hr_x10 / 10.0, r.confidence, a->n_ok[m % SUM_MINUTES]);
        else
            printk("  %2d  (missing)\n", m);
    }
    printk("==========================\n");
}

/* ------------------------------------------------------------------ processing */
static void send_vitals(const struct msg *m, uint32_t now, bool stuck)
{
    lp0_vitals_t v;
    band_vitals(&band, &v);
    v.time = dev.unix_s;
    v.battery_pct = (uint8_t)hw_battery_pct();
    v.flags |= (m->fault ? LP0_FLAG_SENSOR_FAULT : 0) | (stuck ? LP0_FLAG_NOT_CHARGING : 0);
    dev.info.flags = v.flags;
    dev.info.battery_pct = v.battery_pct;
    dev.info.uptime_s = now / 1000;
    if (dev.stream & LP0_STREAM_VITALS) {
        uint8_t b[LP0_VITALS_SIZE];
        lp0_vitals_pack(&v, b);
        lp0_event(&dev, LP0_EVT_VITALS, b, sizeof b);
    }
}

int main(void)
{
    static struct msg m;
    static struct acc a;
    static int16_t ecg[AFE_ECG_MAX + 32];
    int en = 0;
    int hw = hw_init(); /* first: LEDs and motor off, then the supplies the flash needs */
    int rc = store_init();
    if (hw)
        printk("DIY Band: board init failed (%d)\n", hw);

    printk("DIY Band: flash log %s\n", rc ? "INIT FAILED" : "ok");
    printk("band_t state: %u bytes (hr_t %u, lp0_hrv_t %u), raw log %u, sample queue %u\n", (unsigned)sizeof(band_t),
           (unsigned)sizeof(hr_t), (unsigned)sizeof(lp0_hrv_t), (unsigned)sizeof(lp0_raw_t),
           (unsigned)(QUEUE_LEN * sizeof(struct msg)));
    dev = (lp0_dev_t){.send = ble_send,
                      .haptic = do_haptic,
                      .contact = do_contact,
                      .ecg = do_ecg,
                      .set_time = do_time,
                      .room = ble_room,
                      .log = store_log(),
                      .raw = store_raw(),
                      .safety = &safety};
    dev.info.fw_minor = 2;
    band_init(&band, CONFIG_BAND_CONF_THRESH_PCT);
    a.log_first = dev.log ? dev.log->next : 0;
    ble_start(&dev, &lock);
    k_thread_create(&sensor_thread, sensor_stack, K_THREAD_STACK_SIZEOF(sensor_stack), sensor, NULL, NULL, NULL,
                    K_PRIO_PREEMPT(1), K_FP_REGS, K_NO_WAIT);
    k_thread_name_set(&sensor_thread, "sensor");

    bool ecg_was = false, raw_was = false, charging_was = false;
    uint32_t tick = 0;
    for (;;) {
        k_msgq_get(&queue, &m, K_FOREVER);
        hw_alive(GUARD_MAIN);
        if (m.s.end) {
            print_summary(&a);
#ifdef CONFIG_BAND_EXIT_AT_END
            exit(0);
#endif
            continue;
        }
        k_mutex_lock(&lock, K_FOREVER);
        if (m.s.new_stream) { /* the recording starts over */
            print_summary(&a);
            band_init(&band, CONFIG_BAND_CONF_THRESH_PCT);
            memset(&a, 0, sizeof a);
            a.log_first = dev.log ? dev.log->next : 0;
        }
        uint32_t now = k_uptime_get_32();
        tick++;
        dev.now_ms = now;
        dev.unix_s = t0 + now / 1000;
        safety.fault = m.fault; /* no ECG on a failed front end */
        lp0_safety_tick(&safety, now, m.charging);
        if (m.charging != charging_was) /* put on or taken off the dock: be quick to find (the band has no button) */
            ble_wake();
        bool ecg_live = lp0_ecg_tick(&dev); /* switches the ECG off when it must end */
        lp0_alarm_tick(&dev);
        bool stuck = lp0_charge_stuck(&charge, now, m.charging, (uint8_t)hw_battery_pct());
        afe_color(dev.stream & LP0_STREAM_COLOR);

        band_in_t in = {.t_ms = m.s.t_ms,
                        .light = m.s.light,
                        .light2 = {m.s.light2[0], m.s.light2[1]},
                        .acc = {m.s.acc[0], m.s.acc[1], m.s.acc[2]},
                        .epoch = m.s.epoch,
                        .flags = m.s.flags};
        in.flags |= (m.charging ? BAND_CHARGING : 0) | (m.leds ? 0 : BAND_OFF);
        unsigned out = band_push(&band, &in);
        bool light = (in.flags & BAND_LIGHT) && m.leds;

        if (out & BAND_OUT_WINDOW) {
            float ref = m.s.ref;
            bool ok = band.hr_ok;
            printk("t=%4ds HR=%6.1f conf=%.2f gate=%.2f ref=%6.1f %s\n", 8 + 2 * a.nwin, (double)band.win.hr,
                   (double)band.win.conf, (double)band.win.gate, (double)ref, ok ? "" : "REJECTED");
            if (!isnan(ref)) {
                double err = fabs((double)band.win.hr - (double)ref);
                a.err_all += err;
                a.n_ref++;
                if (ok) {
                    a.err_acc += err;
                    a.n_acc_ref++;
                }
            }
            a.nwin++;
            if (ok) {
                a.nacc++;
                ble_hr((uint16_t)(band.win.hr + 0.5f));
            }
        }
        if ((out & BAND_OUT_HRV) && (dev.stream & LP0_STREAM_VITALS)) {
            lp0_hrv_event_t q = {.time = dev.unix_s,
                                 .hr_x10 = (uint16_t)(band.hrv.hr * 10),
                                 .rmssd_x10 = (uint16_t)(band.hrv.rmssd * 10),
                                 .sdnn_x10 = (uint16_t)(band.hrv.sdnn * 10),
                                 .pnn50 = (uint8_t)band.hrv.pnn50,
                                 .beats = band.hrv.beats,
                                 .good_pct = band.hrv.good_pct};
            uint8_t b[LP0_HRV_EVENT_SIZE];
            lp0_hrv_event_pack(&q, b);
            lp0_event(&dev, LP0_EVT_HRV, b, sizeof b);
        }
        if (out & BAND_OUT_SECOND)
            send_vitals(&m, now, stuck);
        if (tick % (10 * LP0_PPG_HZ) == 1) {
            int16_t c;
            band.temp_c100 = hw_temp_read(&c) ? c : 0; /* 0 = none; never an old one */
        }
        if (out & BAND_OUT_MINUTE) {
            lp0_log_record_t r = band.minute;
            r.time = t0 + now / 1000;
            int w = dev.log ? lp0_log_add(dev.log, &r) : -1;
            a.n_ok[a.minutes % SUM_MINUTES] = band.minute_ok;
            printk("[log] minute %d: hr=%.1f conf=%d%% ok=%d/30 (flash %d)\n", a.minutes, r.hr_x10 / 10.0,
                   r.confidence, band.minute_ok, w);
            a.minutes++;
            hw_battery_minute();
            ble_battery((uint8_t)hw_battery_pct());
        }
        if (light && (dev.stream & LP0_STREAM_PPG)) {
            uint32_t q[2] = {m.s.t_ms, m.s.light > 0 ? (uint32_t)m.s.light : 0};
            lp0_event(&dev, LP0_EVT_PPG, (uint8_t *)q, sizeof q);
        }
        if (m.s.has_color && (dev.stream & LP0_STREAM_COLOR)) { /* raw values only */
            uint32_t q[4] = {m.s.t_ms, m.s.color[0], m.s.color[1], m.s.color[2]};
            lp0_event(&dev, LP0_EVT_COLOR, (uint8_t *)q, sizeof q);
        }

        bool raw_now = dev.raw && dev.raw_on && !m.charging;
        if (raw_now && light)
            lp0_raw_ppg(dev.raw, m.s.t_ms, m.s.light > 0 ? (uint32_t)m.s.light : 0);
        if (raw_now && (in.flags & BAND_ACC))
            lp0_raw_acc(dev.raw, m.s.t_ms, m.s.acc[0], m.s.acc[1], m.s.acc[2]);

        if (ecg_live && m.s.n_ecg) {
            band_ecg(&band, m.s.ecg, m.s.n_ecg);
            memcpy(ecg + en, m.s.ecg, m.s.n_ecg * sizeof *ecg);
            en += m.s.n_ecg;
        }
        if (!ecg_live)
            en = 0;
        while (en >= 32) {
            lp0_event(&dev, LP0_EVT_ECG, (uint8_t *)ecg, 64);
            if (raw_now)
                lp0_raw_ecg(dev.raw, m.s.t_ms, ecg, 32);
            en -= 32;
            memmove(ecg, ecg + 32, en * sizeof *ecg);
        }
        if (dev.raw) {
            /* a new block now, while the finger is on its way, and not in the middle of the recording */
            if (ecg_live && !ecg_was && raw_now)
                lp0_raw_reserve(dev.raw, (safety.ecg_len + LP0_ECG_WAIT_MS) / 1000 * 900 / LP0_RAW_BYTES + 2);
            if ((ecg_was && !ecg_live) || (raw_was && !raw_now) || (m.charging && !charging_was))
                lp0_raw_flush(dev.raw);
            /* erasing a 64 KB block takes 150 ms typical, 2 s worst: one every 8 samples lets the queue drain */
            if (dev.raw->state != LP0_RAW_ERASING || (tick % 8 == 0 && !ecg_live))
                lp0_raw_tick(dev.raw);
            if (!ecg_live) /* during an ECG: no bulk transfer over the radio, no clean-up erases */
                lp0_raw_pump(&dev, 4);
        }
        ecg_was = ecg_live;
        raw_was = raw_now;
        charging_was = m.charging;
        if (dev.log) {
            if (tick % 4 == 0 && !ecg_live)
                lp0_log_tick(dev.log);
            if (!ecg_live)
                lp0_log_pump(&dev, 2);
        }
        k_mutex_unlock(&lock);
    }
    return 0;
}
