/* SPDX-License-Identifier: Apache-2.0
 * *** STUBS, not drivers. *** Nothing here talks to hardware. */
#include "hw.h"
static int batt = 100;
bool hw_imu_read(float g[3]) /* STUB BMI270: a band lying flat and still */
{
    g[0] = g[1] = 0.0f;
    g[2] = 1.0f;
    return true;
}
bool hw_temp_read(int16_t *c100) /* STUB TMP117: no reading (logged as 0) */
{
    (void)c100;
    return false;
}
int hw_battery_pct(void) { return batt; } /* STUB nPM1300: 100 %, -1 % a minute, as the firmware before did */
void hw_battery_minute(void)
{
    if (batt > 1)
        batt--;
}
bool hw_vbus_present(void) { return false; } /* STUB nPM1300: never on the dock */
int hw_haptic(uint8_t effect)             /* STUB motor */
{
    (void)effect;
    return -1;
}
void hw_alive(int who) { (void)who; }
int hw_init(void) { return 0; }
unsigned hw_faults(void) { return 0; }
bool hw_leds_blocked(void) { return hw_vbus_present(); }
void hw_boost(bool on) { (void)on; }
bool hw_afe_supply(bool on)
{
    (void)on;
    return true;
}
bool hw_haptic_wants_quiet(void) { return false; }
void hw_haptic_quiet_ack(void) {}
void hw_erase_begin(void) {}
void hw_erase_end(void) {}
