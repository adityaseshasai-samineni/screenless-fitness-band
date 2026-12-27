/* SPDX-License-Identifier: Apache-2.0
 * Everything on I2C_A and around it (nPM1300, BMI270, TMP117), the vibration motor, and the gate that decides
 * whether the LED supply (BOOST_EN) may be on. No OS calls: hw_zephyr.c gives it threads and pins, test/test_board.c
 * gives it chip models.
 *
 * Contexts: board_tick() and board_shutdown() do I2C and belong to ONE thread. board_irq(), board_gate() and the
 * small getters do no I2C and may be called from anywhere, including interrupts; they serialise with io.lock.
 *
 * BOOST_EN is high only if ALL hold: the front end asks for it; its supply (LOADSW1) is confirmed on; the PMIC
 * answered within BOARD_VBUS_FRESH_MS and said no VBUS; the NPM_IRQ line is low (no event waiting); and the second
 * VBUS sense, if the chip has one, sees nothing. Anything unknown means off. */
#ifndef BAND_BOARD_H
#define BAND_BOARD_H
#include <stdbool.h>
#include <stdint.h>
#include "bmi270.h"
#include "haptic.h"
#include "npm1300.h"
#include "tmp117.h"

#define BOARD_TICK_MS 31           /* how often board_tick() is meant to run (also on every NPM_IRQ) */
#define BOARD_VBUS_FRESH_MS 200    /* older knowledge of VBUS is no knowledge */
#define BOARD_BATT_MS 10000
#define BOARD_CHECK_MS 5000        /* read the PMIC settings back */
#define BOARD_TEMP_SETTLE_MS (15 * 60 * 1000) /* no skin temperature this long after charging: the case is warm. A guess */
#define BOARD_IMU_SILENT_MS 1000   /* no accelerometer frame for this long: set it up again */

#define BOARD_F_PMIC 0x01
#define BOARD_F_IMU 0x02
#define BOARD_F_TEMP 0x04
#define BOARD_F_BATTERY 0x08  /* charger error, or no battery found while on the dock */
#define BOARD_F_SUPPLY 0x10   /* a load switch is not in the state asked for */
#define BOARD_F_FLASH 0x20    /* set by board_set_flash_fault() */

typedef struct {
    unsigned (*lock)(void *ctx);
    void (*unlock)(void *ctx, unsigned key);
    void (*boost_pin)(void *ctx, bool on);
    bool (*irq_line)(void *ctx);   /* level of NPM_IRQ */
    bool (*extra_vbus)(void *ctx); /* nRF52840: USBREGSTATUS, fed by nPM1300 VBUSOUT. NULL = none */
    void (*motor)(void *ctx, int duty_pct);
    void *ctx;
} board_io_t;

typedef struct {
    bool ok;
    uint8_t fails;
    uint32_t retry_at;
} board_part_t;

typedef enum { BOARD_VBUS_UNKNOWN, BOARD_VBUS_ABSENT, BOARD_VBUS_PRESENT } board_vbus_t;

typedef struct {
    board_io_t io;
    npm1300_t pmic;
    bmi270_t imu;
    tmp117_t temp;
    haptic_t haptic;
    board_part_t p_pmic, p_imu, p_temp;
    board_vbus_t vbus;
    uint32_t vbus_at, irq_seq;
    bool irq_pending, plugged;
    bool boost_req, boost_on, afe_req, afe_on, flash_req, flash_on, flash_fault;
    float acc_sum[3];
    int acc_n;
    uint32_t imu_at, check_at, batt_at;
    bool warm;        /* charging, or not long since */
    uint32_t warm_at; /* the last moment with VBUS */
    bool batt_wait, batt_valid;
    npm1300_batt_t batt;
    int percent;
} board_t;

/* fill .io, .pmic.bus, .pmic.chg, .imu (bus, cfg, axis) and .temp.bus first. Leaves BOOST_EN and the motor off */
void board_init(board_t *b, uint32_t now);
void board_tick(board_t *b, uint32_t now);
void board_irq(board_t *b);                      /* rising edge of NPM_IRQ: BOOST_EN low, now, no I2C */
void board_gate(board_t *b, uint32_t now);       /* re-apply the BOOST_EN rule (also from a timer) */
void board_boost(board_t *b, uint32_t now, bool request);
bool board_afe_supply(board_t *b, uint32_t now, bool on); /* true once LOADSW1 is in the state asked for */
bool board_leds_blocked(board_t *b, uint32_t now);        /* on the dock, or VBUS not known */
bool board_vbus_present(board_t *b);                      /* known to be on the dock */
bool board_imu(board_t *b, float g[3]);                   /* mean since the last call */
bool board_temp(board_t *b, uint32_t now, int16_t *c100); /* false also on the dock and BOARD_TEMP_SETTLE_MS after it */
int board_percent(board_t *b);
unsigned board_faults(board_t *b);
void board_set_flash_fault(board_t *b, bool on);
int board_shutdown(board_t *b);  /* rails off, ship mode. Stop the front end and the flash first. 0 = entered */
#endif
