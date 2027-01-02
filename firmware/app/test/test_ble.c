/* SPDX-License-Identifier: Apache-2.0
 * The advertising fallback and the connection-parameter switching of src/ble_policy.c. */
#include <stdio.h>
#include "ble_policy.h"

static int all, bad;
#define CHECK(c, ...) do { all++; if (!(c)) { bad++; printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* Apple's rules for a parameter set */
static void rules(int min, int max, int lat, int to)
{
    CHECK(min >= 12 && min % 12 == 0, "min %d: >= 15 ms, in steps of 15 ms", min);
    CHECK(max >= min + 12, "max %d", max);
    CHECK(lat <= 30, "latency %d", lat);
    CHECK(max * 5 / 4 * (lat + 1) <= 2000, "effective interval");
    CHECK(max * 5 / 4 * (lat + 1) * 3 < to * 10, "timeout %d", to);
    CHECK(to * 10 >= 2000 && to * 10 <= 6000, "timeout range");
}

static void adv_from(uint32_t t)
{
    ble_policy_t p = {0};
    CHECK(ble_policy_adv_left(&p, t) == 0, "slow without a reason");
    ble_policy_wake(&p, t);
    CHECK(ble_policy_adv_left(&p, t) == BLE_ADV_FAST_MS, "fast after a wake");
    CHECK(ble_policy_adv_left(&p, t + BLE_ADV_FAST_MS - 1) == 1, "still fast");
    CHECK(ble_policy_adv_left(&p, t + BLE_ADV_FAST_MS) == 0, "then slow");
    CHECK(ble_policy_adv_left(&p, t + 5) == 0, "and stays slow when the clock wraps");
    ble_policy_wake(&p, t + 100000);
    ble_policy_wake(&p, t + 110000);
    CHECK(ble_policy_adv_left(&p, t + 110000) == BLE_ADV_FAST_MS, "a new wake starts again");
}

static void link_from(uint32_t t)
{
    ble_policy_t p = {0};
    ble_policy_connected(&p, t);
    CHECK(ble_policy_link(&p, t, false) == BLE_LINK_KEEP, "nothing during discovery");
    CHECK(ble_policy_link(&p, t + BLE_SETTLE_MS - 1, false) == BLE_LINK_KEEP, "still nothing");
    t += BLE_SETTLE_MS;
    CHECK(ble_policy_link(&p, t, false) == BLE_LINK_SLOW, "idle: slow");
    ble_policy_asked(&p, BLE_LINK_SLOW, true, t);
    CHECK(ble_policy_link(&p, t + 500, false) == BLE_LINK_KEEP, "asked once");
    t += 60000;
    CHECK(ble_policy_link(&p, t, true) == BLE_LINK_FAST, "transfer: fast at once");
    ble_policy_asked(&p, BLE_LINK_FAST, true, t);
    CHECK(ble_policy_link(&p, t + 500, true) == BLE_LINK_KEEP, "asked once");
    t += 20000;
    CHECK(ble_policy_link(&p, t, true) == BLE_LINK_KEEP, "still busy");
    CHECK(ble_policy_link(&p, t + BLE_HOLD_MS - 1, false) == BLE_LINK_KEEP, "held");
    CHECK(ble_policy_link(&p, t + BLE_HOLD_MS, false) == BLE_LINK_SLOW, "then slow again");
    t += BLE_HOLD_MS;
    ble_policy_asked(&p, BLE_LINK_SLOW, false, t);
    CHECK(ble_policy_link(&p, t + BLE_RETRY_MS - 1, false) == BLE_LINK_KEEP, "not again at once");
    CHECK(ble_policy_link(&p, t + BLE_RETRY_MS, false) == BLE_LINK_SLOW, "retried");

    ble_policy_connected(&p, t);
    CHECK(ble_policy_link(&p, t + 100, true) == BLE_LINK_FAST, "a transfer right after connecting");
}

int main(void)
{
    rules(BLE_SLOW_INT_MIN, BLE_SLOW_INT_MAX, BLE_SLOW_LATENCY, BLE_TIMEOUT);
    rules(BLE_FAST_INT_MIN, BLE_FAST_INT_MAX, BLE_FAST_LATENCY, BLE_TIMEOUT);
    adv_from(1000);
    adv_from(0xFFFFFFF0u);
    link_from(1000);
    link_from(0xFFFFF000u);
    printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
