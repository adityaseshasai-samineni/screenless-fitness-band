/* SPDX-License-Identifier: Apache-2.0 */
#include "ble_policy.h"

void ble_policy_wake(ble_policy_t *p, uint32_t now)
{
    p->fast_adv = true;
    p->wake_at = now;
}

uint32_t ble_policy_adv_left(ble_policy_t *p, uint32_t now)
{
    if (p->fast_adv && now - p->wake_at >= BLE_ADV_FAST_MS)
        p->fast_adv = false; /* for good: the clock wraps */
    return p->fast_adv ? BLE_ADV_FAST_MS - (now - p->wake_at) : 0;
}

void ble_policy_connected(ble_policy_t *p, uint32_t now)
{
    p->asked = BLE_LINK_KEEP;
    p->settled = p->was_busy = p->failed = false;
    p->up_at = now;
}

ble_link_t ble_policy_link(ble_policy_t *p, uint32_t now, bool busy)
{
    ble_link_t want = busy ? BLE_LINK_FAST : BLE_LINK_SLOW;
    if (now - p->up_at >= BLE_SETTLE_MS)
        p->settled = true;
    if (p->was_busy && now - p->busy_at >= BLE_HOLD_MS)
        p->was_busy = false;
    if (busy) {
        p->was_busy = true;
        p->busy_at = now;
    } else if (!p->settled || p->was_busy) {
        return BLE_LINK_KEEP;
    }
    if (want == p->asked || (p->failed && now - p->failed_at < BLE_RETRY_MS))
        return BLE_LINK_KEEP;
    return want;
}

void ble_policy_asked(ble_policy_t *p, ble_link_t l, bool ok, uint32_t now)
{
    p->failed = !ok;
    if (ok)
        p->asked = l;
    else
        p->failed_at = now;
}
