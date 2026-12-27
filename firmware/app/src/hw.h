/* SPDX-License-Identifier: Apache-2.0
 * Parts the recorded-stream simulator does not model (BMI270, TMP117, nPM1300, vibration motor). hw_stub.c is a
 * STUB for it; hw_zephyr.c (CONFIG_BAND_HW) is the real thing, over board.c and drivers/. */
#ifndef BAND_HW_H
#define BAND_HW_H
#include <stdbool.h>
#include <stdint.h>
#include "guard.h"
bool hw_imu_read(float g[3]);    /* BMI270: mean acceleration since the last call, g */
bool hw_temp_read(int16_t *c100);/* TMP117: skin temperature, 0.01 C */
int hw_battery_pct(void);        /* nPM1300 */
void hw_battery_minute(void);    /* stub only: pretend drain */
bool hw_vbus_present(void);      /* nPM1300: on the dock, charging or full */
int hw_haptic(uint8_t effect);   /* motor FET; non-zero = not fitted */

void hw_alive(int who);          /* GUARD_SENSOR / GUARD_MAIN: this thread is running; else the watchdog resets */
int hw_init(void);               /* pins, board thread, PMIC, flash supply. Call first */
unsigned hw_faults(void);        /* BOARD_F_ bits (board.h); 0 = all answer */
bool hw_leds_blocked(void);      /* on the dock, or VBUS unknown: no LEDs */
void hw_boost(bool on);          /* request BOOST_EN; the gate in board.c decides */
bool hw_afe_supply(bool on);     /* LOADSW1; true once in effect */
bool hw_haptic_wants_quiet(void);/* stop the LEDs, then call hw_haptic_quiet_ack() */
void hw_haptic_quiet_ack(void);
void hw_erase_begin(void);       /* around every flash erase: never together with the motor */
void hw_erase_end(void);
#endif
