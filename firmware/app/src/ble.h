/* SPDX-License-Identifier: Apache-2.0 */
#ifndef BAND_BLE_H
#define BAND_BLE_H
#include <zephyr/kernel.h>
#include "lp0_core.h"
int ble_start(lp0_dev_t *dev, struct k_mutex *lock);
void ble_send(lp0_dev_t *d, const uint8_t *frame, size_t n);
bool ble_room(lp0_dev_t *d);
void ble_hr(uint16_t bpm);
void ble_battery(uint8_t pct);
void ble_wake(void); /* advertise fast again for a while (no effect when connected) */
#endif
