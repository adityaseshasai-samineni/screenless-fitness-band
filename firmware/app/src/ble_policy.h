/* SPDX-License-Identifier: Apache-2.0
 * When to advertise fast or slowly, and which connection parameters to ask the phone for. Plain C, no Zephyr:
 * src/ble.c does what it says, test/test_ble.c tests it. Times are k_uptime ms and may wrap. */
#ifndef BAND_BLE_POLICY_H
#define BAND_BLE_POLICY_H
#include <stdbool.h>
#include <stdint.h>

/* advertising, in 0.625 ms units */
#define BLE_ADV_FAST_MS 30000   /* after boot, a disconnect, or the dock being plugged / unplugged */
#define BLE_ADV_FAST_MIN 48     /* 30 ms */
#define BLE_ADV_FAST_MAX 96     /* 60 ms: Zephyr's "fast 1", as before */
#define BLE_ADV_SLOW_MIN 1636   /* 1022.5 ms, one of the intervals Apple recommends */
#define BLE_ADV_SLOW_MAX 1636

/* Connection parameters: interval in 1.25 ms units, latency in intervals, timeout in 10 ms units.
 * Apple's Accessory Design Guidelines (the strictest of the phones; Android takes nearly anything) ask for:
 * interval min >= 15 ms and a multiple of 15 ms, max >= min + 15 ms, latency <= 30, max * (latency + 1) <= 2 s,
 * max * (latency + 1) * 3 < timeout. Their editions differ on the timeout (2-6 s, or 6-18 s): 6 s fits both.
 * Idle is a short interval with latency, not a 1 s interval: the radio wakes about once a second all the same, but
 * the band can still send at the next interval and a change back to fast takes about 1 s, not 6.
 * The values in ble.conf (CONFIG_BT_PERIPHERAL_PREF_*) must match the slow set: src/ble.c checks. */
#define BLE_SLOW_INT_MIN 144    /* 180 ms */
#define BLE_SLOW_INT_MAX 168    /* 210 ms; with latency 4 the band listens every 1.05 s at most */
#define BLE_SLOW_LATENCY 4
#define BLE_FAST_INT_MIN 12     /* 15 ms */
#define BLE_FAST_INT_MAX 24     /* 30 ms */
#define BLE_FAST_LATENCY 0
#define BLE_TIMEOUT 600         /* 6 s */

#define BLE_SETTLE_MS 10000     /* after connecting, leave the phone's parameters: discovery and pairing run */
#define BLE_HOLD_MS 5000        /* stay fast this long after the last transfer: the next command may follow */
#define BLE_RETRY_MS 30000      /* after a request that could not be sent */

typedef enum { BLE_LINK_KEEP, BLE_LINK_FAST, BLE_LINK_SLOW } ble_link_t;
typedef struct {
    bool fast_adv;
    uint32_t wake_at;
    ble_link_t asked;
    bool settled, was_busy, failed;
    uint32_t up_at, busy_at, failed_at;
} ble_policy_t;

void ble_policy_wake(ble_policy_t *p, uint32_t now);                 /* open the fast advertising window */
uint32_t ble_policy_adv_left(ble_policy_t *p, uint32_t now);         /* ms of fast advertising left; 0 = slow */
void ble_policy_connected(ble_policy_t *p, uint32_t now);
ble_link_t ble_policy_link(ble_policy_t *p, uint32_t now, bool busy);/* what to ask for now; KEEP = nothing */
void ble_policy_asked(ble_policy_t *p, ble_link_t l, bool ok, uint32_t now);
#endif
