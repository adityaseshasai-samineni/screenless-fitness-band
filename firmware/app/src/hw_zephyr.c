/* SPDX-License-Identifier: Apache-2.0
 * Zephyr glue for board.c (CONFIG_BAND_HW): threads, pins, interrupt, timers, flash supply. Every pin, bus and
 * address comes from devicetree (compatibles "diyband,..." and /zephyr,user). NEVER RUN ON HARDWARE.
 *
 * All traffic on the PMIC / accelerometer / thermometer bus is in the "board" thread; the sensor thread only reads
 * what that thread left, so a part that does not answer never blocks it. */
#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/fatal.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/reboot.h>
#ifdef CONFIG_SOC_NRF52840
#include <hal/nrf_power.h>
#endif
#include "board.h"
#include "sensor/bosch/bmi270/bmi270_config_file.h" /* Bosch's, Apache-2.0, from zephyr/drivers/sensor/bosch/bmi270 */
#include "hw.h"

#define ZU DT_PATH(zephyr_user)
#define PMIC DT_COMPAT_GET_ANY_STATUS_OKAY(diyband_npm1300)
#define IMU DT_COMPAT_GET_ANY_STATUS_OKAY(diyband_bmi270)
#define TEMP DT_COMPAT_GET_ANY_STATUS_OKAY(diyband_tmp117)
BUILD_ASSERT(DT_NODE_EXISTS(PMIC) && DT_NODE_EXISTS(IMU) && DT_NODE_EXISTS(TEMP), "devicetree: see DRIVER_STATUS.md");

static const struct i2c_dt_spec pmic_i2c = I2C_DT_SPEC_GET(PMIC), imu_i2c = I2C_DT_SPEC_GET(IMU),
                                temp_i2c = I2C_DT_SPEC_GET(TEMP);
static const struct gpio_dt_spec npm_irq = GPIO_DT_SPEC_GET(PMIC, int_gpios);
static const struct gpio_dt_spec boost_gpio = GPIO_DT_SPEC_GET(ZU, boost_en_gpios);
#if DT_NODE_HAS_PROP(ZU, pwms) /* PWM: the motor's duty can be reduced */
static const struct pwm_dt_spec motor_pwm = PWM_DT_SPEC_GET_BY_NAME(ZU, motor);
#endif
#if DT_NODE_HAS_PROP(ZU, motor_gpios) && !DT_NODE_HAS_PROP(ZU, pwms)
static const struct gpio_dt_spec motor_gpio = GPIO_DT_SPEC_GET(ZU, motor_gpios);
#endif

static board_t board;
static K_SEM_DEFINE(wake, 0, 1);
static struct gpio_callback npm_cb;
static bool running;

static int bus_write(void *ctx, const uint8_t *b, size_t n)
{
    return i2c_write_dt(ctx, b, n);
}
static int bus_write_read(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
    return i2c_write_read_dt(ctx, w, wn, r, rn);
}
static void bus_sleep(void *ctx, uint32_t us)
{
    ARG_UNUSED(ctx);
    if (us < 100)
        k_busy_wait(us);
    else
        k_usleep(us);
}
#define BUS(spec) ((band_bus_t){bus_write, bus_write_read, bus_sleep, (void *)&(spec)})

static unsigned io_lock(void *c)
{
    ARG_UNUSED(c);
    return irq_lock();
}
static void io_unlock(void *c, unsigned key)
{
    ARG_UNUSED(c);
    irq_unlock(key);
}
static void boost_pin(void *c, bool on)
{
    ARG_UNUSED(c);
    gpio_pin_set_dt(&boost_gpio, on);
}
static bool irq_line(void *c)
{
    ARG_UNUSED(c);
    return gpio_pin_get_dt(&npm_irq) != 0; /* a read error counts as "something waits" */
}
#ifdef CONFIG_SOC_NRF52840
static bool usb_vbus(void *c) /* a second look at VBUS: nPM1300 VBUSOUT feeds the nRF52840's VBUS pin */
{
    ARG_UNUSED(c);
    return (nrf_power_usbregstatus_get(NRF_POWER) & NRF_POWER_USBREGSTATUS_VBUSDETECT_MASK) != 0;
}
#endif

static void motor_drive(int duty_pct)
{
#if DT_NODE_HAS_PROP(ZU, pwms)
    pwm_set_pulse_dt(&motor_pwm, (uint32_t)((uint64_t)motor_pwm.period * (unsigned)duty_pct / 100u));
#elif DT_NODE_HAS_PROP(ZU, motor_gpios) /* no duty, so never above HAPTIC_MAX_DUTY: both boards use PWM, only the
                                        * simulator lands here and its motor stays off under the default cap */
    gpio_pin_set_dt(&motor_gpio, duty_pct >= 90);
#else
    ARG_UNUSED(duty_pct);
#endif
}
static bool motor_running; /* the soft start calls motor() several times: the guard runs from the first */
static void motor_off(struct k_timer *t)
{
    ARG_UNUSED(t);
    motor_running = false;
    motor_drive(0);
}
static K_TIMER_DEFINE(motor_guard, motor_off, NULL); /* off even if the board thread has stopped */
static void motor(void *c, int duty_pct)
{
    ARG_UNUSED(c);
    motor_drive(duty_pct);
    if (!duty_pct)
        k_timer_stop(&motor_guard);
    else if (!motor_running)
        k_timer_start(&motor_guard, K_MSEC(HAPTIC_MAX_MS + 50), K_NO_WAIT);
    motor_running = duty_pct != 0;
}

/* VBUS: the interrupt path goes to the pin without I2C, threads or mutexes */
static void on_npm_irq(const struct device *p, struct gpio_callback *c, uint32_t pins)
{
    ARG_UNUSED(p), ARG_UNUSED(c), ARG_UNUSED(pins);
    board_irq(&board);
    k_sem_give(&wake);
}
static void gate_fn(struct k_timer *t) /* stale knowledge of VBUS closes the gate, whatever the threads do */
{
    ARG_UNUSED(t);
    board_gate(&board, k_uptime_get_32());
}
static K_TIMER_DEFINE(gate_timer, gate_fn, NULL);

/* ------------------------------------------------------------------ after a crash or a hang: reset
 * A reset makes every pin an input; the pull-downs on the board then hold the LED supply and the motor off. */
static guard_t guard;
void hw_alive(int who) { guard_beat(&guard, who, k_uptime_get_32()); }

#if defined(CONFIG_WATCHDOG) && DT_NODE_HAS_STATUS_OKAY(DT_ALIAS(watchdog0))
static const struct device *const wdt = DEVICE_DT_GET(DT_ALIAS(watchdog0));
static int wdt_ch = -1;
static void wdt_begin(void)
{
    const struct wdt_timeout_cfg c = {.window = {.min = 0, .max = GUARD_WDT_MS}, .flags = WDT_FLAG_RESET_SOC};
    if (!device_is_ready(wdt) || (wdt_ch = wdt_install_timeout(wdt, &c)) < 0 ||
        wdt_setup(wdt, WDT_OPT_PAUSE_HALTED_BY_DBG)) {
        wdt_ch = -1;
        printk("board: NO WATCHDOG\n");
    }
}
static void wdt_service(uint32_t now)
{
    if (wdt_ch >= 0 && guard_ok(&guard, now))
        wdt_feed(wdt, wdt_ch);
}
#else
static void wdt_begin(void) {}
static void wdt_service(uint32_t now) { ARG_UNUSED(now); }
#endif

#ifdef CONFIG_REBOOT
void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf)
{
    ARG_UNUSED(esf);
    gpio_pin_set_dt(&boost_gpio, 0);
    printk("FATAL %u: restarting\n", reason);
    sys_reboot(SYS_REBOOT_COLD);
    CODE_UNREACHABLE;
}
#endif

static void board_thread_fn(void *a, void *b, void *c)
{
    ARG_UNUSED(a), ARG_UNUSED(b), ARG_UNUSED(c);
    for (;;) {
        board_tick(&board, k_uptime_get_32());
        hw_alive(GUARD_BOARD);
        wdt_service(k_uptime_get_32());
        k_sem_take(&wake, K_MSEC(BOARD_TICK_MS));
    }
}
K_THREAD_STACK_DEFINE(board_stack, 2048); /* not measured */
static struct k_thread board_thread;

int hw_init(void)
{
    /* LEDs and motor off before anything else */
    if (!gpio_is_ready_dt(&boost_gpio) || gpio_pin_configure_dt(&boost_gpio, GPIO_OUTPUT_INACTIVE))
        return -ENODEV;
#if DT_NODE_HAS_PROP(ZU, motor_gpios) && !DT_NODE_HAS_PROP(ZU, pwms)
    gpio_pin_configure_dt(&motor_gpio, GPIO_OUTPUT_INACTIVE);
#endif
    if (!gpio_is_ready_dt(&npm_irq) || gpio_pin_configure_dt(&npm_irq, GPIO_INPUT))
        return -ENODEV;

    board.io = (board_io_t){.lock = io_lock, .unlock = io_unlock, .boost_pin = boost_pin, .irq_line = irq_line,
                            .motor = motor};
#ifdef CONFIG_SOC_NRF52840
    board.io.extra_vbus = usb_vbus;
#endif
    board.pmic.bus = BUS(pmic_i2c);
    board.pmic.chg = (npm1300_charge_t)NPM1300_BAND_CHARGE;
    board.pmic.chg.charge_ma = DT_PROP(PMIC, charge_current_milliamp);
    board.pmic.chg.vterm_mv = DT_PROP(PMIC, term_millivolt);
    board.pmic.chg.vterm_warm_mv = DT_PROP(PMIC, term_warm_millivolt);
    board.pmic.chg.vbus_ma = DT_PROP(PMIC, vbus_limit_milliamp);
    board.imu = (bmi270_t){.bus = BUS(imu_i2c),
                           .cfg = bmi270_config_file_max_fifo,
                           .cfg_len = sizeof(bmi270_config_file_max_fifo),
                           .axis = DT_PROP(IMU, axis_order)};
    board.temp.bus = BUS(temp_i2c);
    board_init(&board, k_uptime_get_32());
#ifdef CONFIG_HWINFO
    uint32_t cause;
    if (!hwinfo_get_reset_cause(&cause)) {
        printk("reset cause 0x%x%s%s\n", cause, cause & RESET_WATCHDOG ? " WATCHDOG" : "",
               cause & RESET_SOFTWARE ? " SOFTWARE (or crash)" : "");
        hwinfo_clear_reset_cause();
    }
#endif
    guard_init(&guard, k_uptime_get_32());
    wdt_begin();

    gpio_init_callback(&npm_cb, on_npm_irq, BIT(npm_irq.pin));
    if (gpio_add_callback(npm_irq.port, &npm_cb) || gpio_pin_interrupt_configure_dt(&npm_irq, GPIO_INT_EDGE_TO_ACTIVE))
        printk("board: no PMIC interrupt, VBUS by polling only\n");
    k_thread_create(&board_thread, board_stack, K_THREAD_STACK_SIZEOF(board_stack), board_thread_fn, NULL, NULL, NULL,
                    K_PRIO_PREEMPT(0), K_FP_REGS, K_NO_WAIT);
    k_thread_name_set(&board_thread, "board");
    k_timer_start(&gate_timer, K_MSEC(50), K_MSEC(50));
    running = true;

    /* The flash is on LOADSW2 (zephyr,deferred-init): start its driver once the switch is closed. */
#if DT_NODE_EXISTS(DT_PHANDLE(ZU, flash))
    for (int i = 0; i < 50 && !board.flash_on; i++)
        k_msleep(10);
    k_msleep(6); /* power-up: tVSL 20 us, tPUW 5 ms (W25Q128JW) */
    if (!board.flash_on || device_init(DEVICE_DT_GET(DT_PHANDLE(ZU, flash)))) {
        board_set_flash_fault(&board, true);
        return -EIO;
    }
#endif
    return 0;
}

bool hw_imu_read(float g[3]) { return running && board_imu(&board, g); }
bool hw_temp_read(int16_t *c100) { return running && board_temp(&board, k_uptime_get_32(), c100); }
int hw_battery_pct(void) { return board_percent(&board); } /* rough: from voltage (npm1300.c); 0 = not yet read */
void hw_battery_minute(void) {}
bool hw_vbus_present(void) { return running && board_vbus_present(&board); }
bool hw_leds_blocked(void) { return !running || board_leds_blocked(&board, k_uptime_get_32()); }
unsigned hw_faults(void) { return running ? board_faults(&board) : BOARD_F_PMIC; }
void hw_boost(bool on)
{
    if (running)
        board_boost(&board, k_uptime_get_32(), on);
}
bool hw_afe_supply(bool on) { return running && board_afe_supply(&board, k_uptime_get_32(), on); }
int hw_haptic(uint8_t effect)
{
    if (!running)
        return -1;
    unsigned key = irq_lock();
    int e = haptic_request(&board.haptic, k_uptime_get_32(), effect);
    irq_unlock(key);
    return e;
}
bool hw_haptic_wants_quiet(void) { return haptic_wants_quiet(&board.haptic); }
void hw_haptic_quiet_ack(void)
{
    unsigned key = irq_lock();
    haptic_quiet_ack(&board.haptic);
    irq_unlock(key);
}
void hw_erase_begin(void)
{
    for (;;) { /* the motor stops by itself within HAPTIC_MAX_MS */
        unsigned key = irq_lock();
        bool ok = !running || haptic_erase_begin(&board.haptic);
        irq_unlock(key);
        if (ok)
            return;
        k_msleep(10);
    }
}
void hw_erase_end(void)
{
    unsigned key = irq_lock();
    haptic_erase_end(&board.haptic);
    irq_unlock(key);
}
/* Ship mode: stop the front end and the logs first, then board_shutdown(&board). Nothing calls it yet. */
