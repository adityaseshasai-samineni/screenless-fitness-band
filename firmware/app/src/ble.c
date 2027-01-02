/* SPDX-License-Identifier: Apache-2.0
 * Heart Rate, Battery and Device Information as before, plus loop0's command / event service.
 * Parts from loop0 firmware/app/src/ble.c, Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0.
 * CHANGED for the DIY Band (2026-12): advertising keeps 0x180D in the main packet, MTU check, locking.
 * CHANGED (2027-01): slow advertising after 30 s, slow / fast connection parameters (ble_policy.h). */
#include <zephyr/sys/printk.h>
#include "ble.h"
#include "ble_policy.h"
#ifdef CONFIG_BAND_BLE
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/bluetooth/services/hrs.h>
#include <zephyr/settings/settings.h>

#define ENC(...) BT_UUID_128_ENCODE(__VA_ARGS__)
static lp0_dev_t *dev;
static struct k_mutex *mtx;
static struct bt_conn *conn;
static struct k_work_delayable adv_work, link_work;
static ble_policy_t pol;
static bool ready, advertising, adv_is_fast;
#define LINK_POLL K_MSEC(500)
BUILD_ASSERT(CONFIG_BT_PERIPHERAL_PREF_MIN_INT == BLE_SLOW_INT_MIN && CONFIG_BT_PERIPHERAL_PREF_MAX_INT == BLE_SLOW_INT_MAX &&
                 CONFIG_BT_PERIPHERAL_PREF_LATENCY == BLE_SLOW_LATENCY && CONFIG_BT_PERIPHERAL_PREF_TIMEOUT == BLE_TIMEOUT,
             "ble.conf and ble_policy.h differ");
static bool hrs_ntf_enabled;
/* Zephyr makes the caller wait when no send buffer is free. That would stall the logs and downloads, so we count
 * frames on their way and never ask for a buffer that may not be there. */
static atomic_t flying;
#define FLY_MAX (CONFIG_BT_ATT_TX_COUNT - 3) /* spare: heart rate, battery, the reply to a write */
#define FLY_BULK (FLY_MAX - 3)               /* downloads leave room for live data and replies */
BUILD_ASSERT(FLY_BULK >= 2, "raise CONFIG_BT_ATT_TX_COUNT");

static void sent(struct bt_conn *c, void *u)
{
    ARG_UNUSED(c), ARG_UNUSED(u);
    if (atomic_dec(&flying) <= 0)
        atomic_set(&flying, 0);
}
static const struct bt_uuid_128 u_svc = BT_UUID_INIT_128(ENC(LP0_UUID_SERVICE)),
                                u_cmd = BT_UUID_INIT_128(ENC(LP0_UUID_COMMAND)),
                                u_evt = BT_UUID_INIT_128(ENC(LP0_UUID_EVENT));
static ssize_t on_cmd(struct bt_conn *c, const struct bt_gatt_attr *a, const void *b, uint16_t n, uint16_t off,
                      uint8_t fl)
{
    ARG_UNUSED(c), ARG_UNUSED(a), ARG_UNUSED(fl);
    if (off)
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    k_mutex_lock(mtx, K_FOREVER);
    dev->now_ms = k_uptime_get_32();
    lp0_receive(dev, b, n);
    k_mutex_unlock(mtx);
    k_work_reschedule(&link_work, K_NO_WAIT); /* a download or stream may have started */
    return n;
}
static void ccc(const struct bt_gatt_attr *a, uint16_t v)
{
    ARG_UNUSED(a);
    if (!v)
        dev->stream = 0;
}
/* health data: only a paired, encrypted phone may write or subscribe */
BT_GATT_SERVICE_DEFINE(svc, BT_GATT_PRIMARY_SERVICE(&u_svc),
                       BT_GATT_CHARACTERISTIC(&u_cmd.uuid, BT_GATT_CHRC_WRITE, BT_GATT_PERM_WRITE_ENCRYPT, NULL,
                                              on_cmd, NULL),
                       BT_GATT_CHARACTERISTIC(&u_evt.uuid, BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_NONE, NULL, NULL, NULL),
                       BT_GATT_CCC(ccc, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE_ENCRYPT));

/* phone apps look for 0x180D in the main advertisement; the 128-bit service goes into the scan response */
static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(BT_UUID_HRS_VAL), BT_UUID_16_ENCODE(BT_UUID_BAS_VAL),
                  BT_UUID_16_ENCODE(BT_UUID_DIS_VAL)),
};
static const struct bt_data sd[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, ENC(LP0_UUID_SERVICE)),
};
static void adv(struct k_work *w)
{
    ARG_UNUSED(w);
    k_mutex_lock(mtx, K_FOREVER);
    bool busy = conn != NULL;
    uint32_t left = ble_policy_adv_left(&pol, k_uptime_get_32());
    k_mutex_unlock(mtx);
    if (!ready || busy)
        return;
    bool fast = left != 0;
    if (!advertising || fast != adv_is_fast) {
        if (advertising)
            bt_le_adv_stop();
        advertising = false;
        const struct bt_le_adv_param p = BT_LE_ADV_PARAM_INIT(BT_LE_ADV_OPT_CONN,
                                                              fast ? BLE_ADV_FAST_MIN : BLE_ADV_SLOW_MIN,
                                                              fast ? BLE_ADV_FAST_MAX : BLE_ADV_SLOW_MAX, NULL);
        int e = bt_le_adv_start(&p, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
        if (e) {
            printk("advertising failed (%d)\n", e);
            k_work_reschedule(&adv_work, K_SECONDS(1));
            return;
        }
        advertising = true;
        adv_is_fast = fast;
        printk("Advertising as \"%s\", %s\n", CONFIG_BT_DEVICE_NAME, fast ? "fast" : "slow");
    }
    if (fast)
        k_work_reschedule(&adv_work, K_MSEC(left));
}
void ble_wake(void)
{
    if (!ready)
        return;
    ble_policy_wake(&pol, k_uptime_get_32()); /* the caller holds the lock */
    k_work_reschedule(&adv_work, K_NO_WAIT);
}
/* ask for fast parameters while data is moving, slow ones otherwise */
static void link_tick(struct k_work *w)
{
    ARG_UNUSED(w);
    k_mutex_lock(mtx, K_FOREVER);
    struct bt_conn *c = conn ? bt_conn_ref(conn) : NULL;
    bool busy = dev->stream || dev->log_left || dev->raw_left || (dev->safety && dev->safety->ecg_phase);
    ble_link_t l = c ? ble_policy_link(&pol, k_uptime_get_32(), busy) : BLE_LINK_KEEP;
    k_mutex_unlock(mtx);
    if (!c)
        return;
    if (l != BLE_LINK_KEEP) {
        bool f = l == BLE_LINK_FAST;
        const struct bt_le_conn_param p = BT_LE_CONN_PARAM_INIT(
            f ? BLE_FAST_INT_MIN : BLE_SLOW_INT_MIN, f ? BLE_FAST_INT_MAX : BLE_SLOW_INT_MAX,
            f ? BLE_FAST_LATENCY : BLE_SLOW_LATENCY, BLE_TIMEOUT);
        int e = bt_conn_le_param_update(c, &p);
        if (e && e != -EALREADY)
            printk("connection parameters not sent (%d)\n", e);
        ble_policy_asked(&pol, l, !e || e == -EALREADY, k_uptime_get_32());
    }
    bt_conn_unref(c);
    k_work_reschedule(&link_work, LINK_POLL);
}
static void connected(struct bt_conn *c, uint8_t e)
{
    printk("BLE %s\n", e ? "connection failed" : "connected");
    advertising = false; /* the controller has stopped it */
    if (!e) {
        atomic_set(&flying, 0);
        k_mutex_lock(mtx, K_FOREVER);
        ble_policy_connected(&pol, k_uptime_get_32());
        conn = bt_conn_ref(c);
        k_mutex_unlock(mtx);
        k_work_reschedule(&link_work, LINK_POLL);
    }
}
static void disconnected(struct bt_conn *c, uint8_t reason)
{
    ARG_UNUSED(c);
    printk("BLE disconnected (0x%02x)\n", reason);
    k_mutex_lock(mtx, K_FOREVER);
    hrs_ntf_enabled = false;
    if (conn) {
        bt_conn_unref(conn);
        conn = NULL;
    }
    dev->stream = 0;
    dev->log_left = 0;
    dev->raw_left = 0;
    ble_policy_wake(&pol, k_uptime_get_32());
    k_mutex_unlock(mtx);
}
static void recycled(void) { k_work_reschedule(&adv_work, K_NO_WAIT); }
BT_CONN_CB_DEFINE(conn_cbs) = {.connected = connected, .disconnected = disconnected, .recycled = recycled};

static void ntf_changed(bool enabled)
{
    hrs_ntf_enabled = enabled;
    printk("HRS notifications %s\n", enabled ? "enabled" : "disabled");
}
static struct bt_hrs_cb hrs_cb = {.ntf_changed = ntf_changed};

void ble_send(lp0_dev_t *d, const uint8_t *f, size_t n)
{
    ARG_UNUSED(d);
    if (!conn || atomic_get(&flying) >= FLY_MAX || n + 3 > bt_gatt_get_mtu(conn))
        return; /* the link is stuck or its MTU too small: drop it, the phone asks again */
    struct bt_gatt_notify_params p = {.attr = &svc.attrs[4], .data = f, .len = (uint16_t)n, .func = sent};
    atomic_inc(&flying);
    if (bt_gatt_notify_cb(conn, &p))
        sent(conn, NULL);
}
bool ble_room(lp0_dev_t *d)
{
    ARG_UNUSED(d);
    return conn && atomic_get(&flying) < FLY_BULK;
}
void ble_hr(uint16_t bpm)
{
    if (hrs_ntf_enabled)
        bt_hrs_notify(bpm);
}
void ble_battery(uint8_t pct) { bt_bas_set_battery_level(pct); }
int ble_start(lp0_dev_t *d, struct k_mutex *l)
{
    dev = d;
    mtx = l;
    k_work_init_delayable(&adv_work, adv);
    k_work_init_delayable(&link_work, link_tick);
    int e = bt_enable(NULL);
    if (e) {
        printk("bt_enable failed (%d)\n", e);
        return e;
    }
    if (IS_ENABLED(CONFIG_BT_SETTINGS))
        settings_load();
    bt_hrs_cb_register(&hrs_cb);
    ready = true;
    ble_wake();
    return 0;
}
#else
int ble_start(lp0_dev_t *d, struct k_mutex *l) { ARG_UNUSED(d), ARG_UNUSED(l); return 0; }
void ble_send(lp0_dev_t *d, const uint8_t *f, size_t n) { ARG_UNUSED(d), ARG_UNUSED(f), ARG_UNUSED(n); }
bool ble_room(lp0_dev_t *d) { ARG_UNUSED(d); return false; }
void ble_hr(uint16_t bpm) { ARG_UNUSED(bpm); }
void ble_battery(uint8_t pct) { ARG_UNUSED(pct); }
void ble_wake(void) {}
#endif
