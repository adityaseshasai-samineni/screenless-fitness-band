/* SPDX-License-Identifier: Apache-2.0
 * afe_ecg / afe_contact come from the processing and Bluetooth threads, afe_next from the sensor thread:
 * a mutex keeps the I2C sequences whole.
 * The charger handling follows loop0 firmware/app/src/afe.c, Copyright 2026 Het Bhavsar,
 * https://github.com/Het-Bhavsar/loop0. CHANGED for the DIY Band (2026-12). */
#include <errno.h>
#include <math.h>
#include <string.h>
#include <zephyr/kernel.h>
#include "afe.h"
#include "band.h"
#include "hw.h"

static K_MUTEX_DEFINE(afe_lock);

#ifndef CONFIG_BAND_AFE_ADPD4101
/* ------------------------------------------------------------------ recorded stream (green + accel, 32 Hz) */
#include "stream_data.h"
static bool leds = true, want_ecg, want_color;
static K_SEM_DEFINE(tick_sem, 0, 1);
static void tick_fn(struct k_timer *t) { ARG_UNUSED(t); k_sem_give(&tick_sem); }
static K_TIMER_DEFINE(tick, tick_fn, NULL);
static int pos;
static uint32_t ecg_n, ecg_t0;

int afe_init(void)
{
    k_timer_start(&tick, K_USEC(31250), K_USEC(31250)); /* 32 Hz */
    return 0;
}
static float hump(float x, float c, float w)
{
    x = (x - c) / w;
    return expf(-0.5f * x * x);
}
void afe_next(afe_sample_t *s)
{
    k_sem_take(&tick_sem, K_FOREVER);
    memset(s, 0, sizeof *s);
    s->ref = NAN;
    s->t_ms = k_uptime_get_32();
    s->flags = BAND_SIM;
    if (pos >= stream_n) {
        if (!IS_ENABLED(CONFIG_BAND_LOOP_STREAM)) {
            s->end = true;
            return;
        }
        pos = 0;
        s->new_stream = true;
    }
    s->light = stream_data[pos][0];
    memcpy(s->acc, &stream_data[pos][1], sizeof s->acc);
    s->flags |= BAND_ACC | (leds ? BAND_LIGHT : 0);
    int w = pos + 1 - 256; /* a window completes at samples 256, 320, ... */
    if (w >= 0 && w % 64 == 0 && w / 64 < stream_nref)
        s->ref = stream_ref[w / 64];
    pos++;
    k_mutex_lock(&afe_lock, K_FOREVER);
    if (want_ecg) { /* made-up ECG at 60 beats a minute, 8 samples per light sample */
        for (int i = 0; i < LP0_ECG_HZ / LP0_PPG_HZ; i++) {
            float t = (float)(ecg_n++ % LP0_ECG_HZ) / LP0_ECG_HZ;
            s->ecg[s->n_ecg++] = (int16_t)(1000.0f * (.12f * hump(t, .10f, .02f) + hump(t, .20f, .01f) -
                                                     .2f * hump(t, .225f, .009f) + .28f * hump(t, .42f, .045f)));
        }
    }
    k_mutex_unlock(&afe_lock);
}
bool afe_tick(bool vbus) /* a recording has no LEDs: on the dock the light is just left out */
{
    leds = !vbus;
    if (hw_haptic_wants_quiet())
        hw_haptic_quiet_ack();
    return false;
}
int afe_ecg(bool on)
{
    if (on && !leds)
        return -EIO; /* stopped: charger or fault */
    k_mutex_lock(&afe_lock, K_FOREVER);
    want_ecg = on;
    ecg_n = 0;
    ecg_t0 = k_uptime_get_32();
    k_mutex_unlock(&afe_lock);
    return 0;
}
void afe_color(bool on) { want_color = on; } /* the recording has no red or infrared: nothing to give */
uint32_t afe_quiet_us(uint32_t need) { ARG_UNUSED(need); return 0; } /* a recording has no measuring moments */
int afe_contact(void) /* a pretend finger lands one second after the start */
{
    return want_ecg && k_uptime_get_32() - ecg_t0 > 1000;
}

#else
/* ------------------------------------------------------------------ ADPD4101 on I2C, never run on silicon */
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/irq.h>
#include "adpd4101.h"
#include "front.h"
#include "quiet.h"
#define ZU DT_PATH(zephyr_user)
#define BUS_NODE COND_CODE_1(DT_NODE_HAS_PROP(ZU, adpd_i2c), (DT_PHANDLE(ZU, adpd_i2c)), (DT_NODELABEL(i2c0)))
#define ADPD_ADDR DT_PROP_OR(ZU, adpd_i2c_addr, ADPD_I2C_ADDR)
static const struct device *const bus = DEVICE_DT_GET(BUS_NODE);
static const struct gpio_dt_spec irq_pin = GPIO_DT_SPEC_GET(ZU, adpd_int_gpios);   /* ADPD GPIO0: data ready */
static const struct gpio_dt_spec trig_pin = GPIO_DT_SPEC_GET(ZU, adpd_gpio1_gpios); /* ADPD GPIO1: time stamp */
#ifndef CONFIG_BAND_HW /* with the board drivers, BOOST_EN belongs to the gate in board.c */
static const struct gpio_dt_spec boost_pin = GPIO_DT_SPEC_GET(ZU, boost_en_gpios); /* TPS61299 EN: LED supply */
#endif
static K_SEM_DEFINE(ready_sem, 0, 1);
static struct gpio_callback irq_cb;
static atomic_t edge_us; /* when the last measurement ended */
static void on_ready(const struct device *p, struct gpio_callback *c, uint32_t pins)
{
    ARG_UNUSED(p), ARG_UNUSED(c), ARG_UNUSED(pins);
    atomic_set(&edge_us, (atomic_val_t)(uint32_t)k_ticks_to_us_floor64(k_uptime_ticks()));
    k_sem_give(&ready_sem);
}
static int i2c_wr(void *c, const uint8_t *b, size_t n)
{
    ARG_UNUSED(c);
    return i2c_write(bus, b, n, ADPD_ADDR);
}
static int i2c_rd(void *c, const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
    ARG_UNUSED(c);
    return i2c_write_read(bus, ADPD_ADDR, w, wn, r, rn);
}
static void nap(void *c, int ms)
{
    ARG_UNUSED(c);
    k_msleep(ms);
}
static uint32_t stamp(void *c) /* times the front end's clock against ours */
{
    ARG_UNUSED(c);
    unsigned int key = irq_lock();
    int64_t now, was = k_uptime_ticks();
#ifdef CONFIG_ARCH_POSIX
    now = was; /* simulated time does not move inside a locked loop */
#else
    do {
        now = k_uptime_ticks();
    } while (now == was);
#endif
    gpio_pin_set_dt(&trig_pin, 1);
    k_busy_wait(3);
    gpio_pin_set_dt(&trig_pin, 0);
    irq_unlock(key);
    return (uint32_t)k_ticks_to_us_near64(now);
}
static adpd4101_t chip = {.bus = {i2c_wr, i2c_rd, nap, stamp, NULL}};
static front_t front;
static bool wired, learned;
static uint32_t dock_t0;

static void led_power(bool on) /* hw_led_power: BOOST_EN, P1.11 on the band */
{
#ifdef CONFIG_BAND_HW
    hw_boost(on);
#else
    gpio_pin_set_dt(&boost_pin, on);
#endif
}

int afe_init(void)
{
    if (!device_is_ready(bus) || !gpio_is_ready_dt(&irq_pin) || !gpio_is_ready_dt(&trig_pin))
        return -ENODEV;
    int e = 0;
#ifndef CONFIG_BAND_HW
    if (!gpio_is_ready_dt(&boost_pin))
        return -ENODEV;
    e = gpio_pin_configure_dt(&boost_pin, GPIO_OUTPUT_INACTIVE); /* first: LEDs unpowered */
#endif
    e = e ? e : i2c_configure(bus, I2C_MODE_CONTROLLER | I2C_SPEED_SET(I2C_SPEED_FAST)); /* 400 kHz */
    e = e ? e : gpio_pin_configure_dt(&trig_pin, GPIO_OUTPUT_INACTIVE);
    e = e ? e : gpio_pin_configure_dt(&irq_pin, GPIO_INPUT);
    gpio_init_callback(&irq_cb, on_ready, BIT(irq_pin.pin));
    e = e ? e : gpio_add_callback(irq_pin.port, &irq_cb);
    e = e ? e : gpio_pin_interrupt_configure_dt(&irq_pin, GPIO_INT_EDGE_TO_ACTIVE);
    front_init(&front, &chip, led_power);
#ifdef CONFIG_BAND_HW
    front.supply = hw_afe_supply;
#endif
    wired = e == 0; /* the chip itself is started, and re-started, by afe_tick() */
    return e;
}
bool afe_tick(bool vbus)
{
    if (!wired)
        return true;
    k_mutex_lock(&afe_lock, K_FOREVER);
    uint32_t now = k_uptime_get_32();
    front_tick(&front, now, hw_leds_blocked()); /* unknown VBUS counts as VBUS */
    if (front_hold(&front, now, hw_haptic_wants_quiet()))
        hw_haptic_quiet_ack();
    /* Off the wrist, nothing touches the electrodes: learn that level once per visit to the dock. */
    if (!vbus) {
        dock_t0 = now;
        learned = false;
    } else if (!learned && now - dock_t0 > 10000) {
        learned = front_learn_open(&front) == 0;
    }
    bool fault = front_fault(&front);
    k_mutex_unlock(&afe_lock);
    return fault;
}
void afe_next(afe_sample_t *s)
{
    k_sem_take(&ready_sem, K_MSEC(chip.mode == ADPD_STOP ? 31 : 100));
    memset(s, 0, sizeof *s);
    s->ref = NAN;
    s->t_ms = k_uptime_get_32();
    k_mutex_lock(&afe_lock, K_FOREVER);
    if (wired && front.ready && chip.mode != ADPD_STOP) {
        int e = adpd4101_poll(&chip); /* also without an interrupt: the line may be broken */
        if (e == ADPD_LOST)
            s->flags |= BAND_LOST;
        else if (e)
            s->err = -EIO;
        if (!s->err && !adpd4101_ppg(&chip, &s->light)) {
            s->flags |= BAND_LIGHT | BAND_DC | BAND_TWO;
            memcpy(s->light2, chip.ppg_ch, sizeof s->light2);
            front_sample(&front, s->t_ms);
            if (chip.mode == ADPD_COLOR) {
                memcpy(s->color, chip.color, sizeof s->color);
                s->has_color = true;
            }
            s->epoch = chip.epoch;
            if (adpd4101_agc(&chip))
                s->err = -EIO;
        }
        if (s->err)
            front_fail(&front, k_uptime_get_32()); /* LEDs off now; re-start with back-off */
        else
            s->n_ecg = (uint8_t)adpd4101_ecg_uv(&chip, s->ecg, AFE_ECG_MAX);
    }
    k_mutex_unlock(&afe_lock);
    if (hw_imu_read(s->acc))
        s->flags |= BAND_ACC;
}
uint32_t afe_quiet_us(uint32_t need)
{
    adpd4101_mode_t m = chip.mode; /* one word; a stale value costs one badly timed flash program */
    if (!wired || m == ADPD_STOP)
        return 0;
    return quiet_wait_us((uint32_t)k_ticks_to_us_floor64(k_uptime_ticks()), (uint32_t)atomic_get(&edge_us),
                         1000000u / (m == ADPD_PPG_ECG ? ADPD_ECG_HZ : ADPD_PPG_HZ * adpd4101_bursts(&chip)), need);
}
int afe_ecg(bool on)
{
    if (!wired)
        return on ? -EIO : 0;
    k_mutex_lock(&afe_lock, K_FOREVER);
    int e = front_ecg(&front, k_uptime_get_32(), on);
    k_mutex_unlock(&afe_lock);
    return e;
}
void afe_color(bool on)
{
    if (!wired)
        return;
    k_mutex_lock(&afe_lock, K_FOREVER);
    front_color(&front, k_uptime_get_32(), on);
    k_mutex_unlock(&afe_lock);
}
int afe_contact(void)
{
    if (!wired)
        return -EIO;
    k_mutex_lock(&afe_lock, K_FOREVER);
    int c = front_contact(&front, k_uptime_get_32());
    k_mutex_unlock(&afe_lock);
    return c;
}
#endif
