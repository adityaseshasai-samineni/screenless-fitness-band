/* SPDX-License-Identifier: Apache-2.0 */
#include "board.h"
#include <string.h>

#define LOCK(b) unsigned key_ = (b)->io.lock((b)->io.ctx)
#define UNLOCK(b) (b)->io.unlock((b)->io.ctx, key_)

static bool due(uint32_t now, uint32_t at) { return (int32_t)(now - at) >= 0; }

static void part_fail(board_part_t *p, uint32_t now)
{
    static const uint16_t WAIT_S[] = {1, 5, 30, 60};
    p->ok = false;
    p->retry_at = now + 1000u * WAIT_S[p->fails < 3 ? p->fails : 3];
    if (p->fails < 255)
        p->fails++;
}

/* called with the lock held */
static bool vbus_clear(board_t *b, uint32_t now)
{
    return b->vbus == BOARD_VBUS_ABSENT && (int32_t)(now - b->vbus_at) <= BOARD_VBUS_FRESH_MS &&
           !b->io.irq_line(b->io.ctx) && !(b->io.extra_vbus && b->io.extra_vbus(b->io.ctx));
}
static void gate_locked(board_t *b, uint32_t now)
{
    b->boost_on = b->boost_req && b->afe_req && b->afe_on && vbus_clear(b, now);
    b->io.boost_pin(b->io.ctx, b->boost_on);
}

void board_gate(board_t *b, uint32_t now)
{
    LOCK(b);
    gate_locked(b, now);
    UNLOCK(b);
}

void board_boost(board_t *b, uint32_t now, bool request)
{
    LOCK(b);
    b->boost_req = request;
    gate_locked(b, now);
    UNLOCK(b);
}

void board_irq(board_t *b)
{
    b->io.boost_pin(b->io.ctx, false); /* first, before even the lock */
    LOCK(b);
    b->io.boost_pin(b->io.ctx, false);
    b->boost_on = false;
    b->vbus = BOARD_VBUS_UNKNOWN; /* until the board thread has asked */
    b->irq_pending = true;
    b->irq_seq++;
    UNLOCK(b);
}

bool board_afe_supply(board_t *b, uint32_t now, bool on)
{
    LOCK(b);
    b->afe_req = on;
    gate_locked(b, now); /* switching off: the boost goes down before the switch */
    bool r = b->p_pmic.ok && b->afe_on == on;
    UNLOCK(b);
    return r;
}

bool board_leds_blocked(board_t *b, uint32_t now)
{
    LOCK(b);
    bool r = !vbus_clear(b, now);
    UNLOCK(b);
    return r;
}

bool board_vbus_present(board_t *b)
{
    LOCK(b);
    bool r = b->vbus == BOARD_VBUS_PRESENT || (b->io.extra_vbus && b->io.extra_vbus(b->io.ctx));
    UNLOCK(b);
    return r;
}

bool board_imu(board_t *b, float g[3])
{
    LOCK(b);
    int n = b->acc_n;
    for (int k = 0; k < 3; k++) {
        if (n)
            g[k] = b->acc_sum[k] / (float)n;
        b->acc_sum[k] = 0;
    }
    b->acc_n = 0;
    UNLOCK(b);
    return n > 0;
}

bool board_temp(board_t *b, uint32_t now, int16_t *c100)
{
    LOCK(b);
    bool r = b->p_temp.ok && !b->warm && tmp117_get(&b->temp, now, c100);
    UNLOCK(b);
    return r;
}

int board_percent(board_t *b) { return b->percent; }

unsigned board_faults(board_t *b)
{
    LOCK(b);
    unsigned f = (b->p_pmic.ok ? 0 : BOARD_F_PMIC) | (b->p_imu.ok ? 0 : BOARD_F_IMU) |
                 (b->p_temp.ok ? 0 : BOARD_F_TEMP) | (b->flash_fault ? BOARD_F_FLASH : 0);
    if (b->batt_valid && (b->batt.error || (b->vbus == BOARD_VBUS_PRESENT && !(b->batt.status & NPM_CHG_BATTERY))))
        f |= BOARD_F_BATTERY;
    if (b->p_pmic.ok && (b->afe_on != b->afe_req || b->flash_on != b->flash_req))
        f |= BOARD_F_SUPPLY;
    UNLOCK(b);
    return f;
}

void board_set_flash_fault(board_t *b, bool on) { b->flash_fault = on; }

void board_init(board_t *b, uint32_t now)
{
    b->p_pmic = b->p_imu = b->p_temp = (board_part_t){.retry_at = now};
    b->vbus = BOARD_VBUS_UNKNOWN;
    b->irq_pending = b->plugged = b->warm = false;
    b->boost_req = b->boost_on = b->afe_req = b->afe_on = b->flash_on = b->flash_fault = false;
    b->flash_req = true; /* the flash stays powered and sleeps in deep power-down */
    b->acc_n = 0;
    memset(b->acc_sum, 0, sizeof b->acc_sum);
    b->batt_wait = b->batt_valid = false;
    b->percent = 0;
    b->io.boost_pin(b->io.ctx, false);
    haptic_init(&b->haptic, b->io.motor, b->io.ctx);
}

/* ask the PMIC about VBUS. An interrupt during the question voids the answer */
static int vbus_poll(board_t *b, uint32_t now)
{
    uint32_t seq;
    {
        LOCK(b);
        seq = b->irq_seq;
        UNLOCK(b);
    }
    bool present = true;
    DRV_TRY(npm1300_vbus(&b->pmic, &present));
    {
        LOCK(b);
        if (seq == b->irq_seq) {
            b->vbus = present ? BOARD_VBUS_PRESENT : BOARD_VBUS_ABSENT;
            b->vbus_at = now;
        }
        gate_locked(b, now);
        UNLOCK(b);
    }
    return DRV_OK;
}

static int supply(board_t *b, bool verify)
{
    bool want_afe, want_flash;
    {
        LOCK(b);
        want_afe = b->afe_req;
        want_flash = b->flash_req;
        UNLOCK(b);
    }
    if (want_afe == b->afe_on && want_flash == b->flash_on && !verify)
        return DRV_OK;
    if (want_flash != b->flash_on)
        DRV_TRY(npm1300_loadsw(&b->pmic, 2, want_flash));
    if (want_afe != b->afe_on)
        DRV_TRY(npm1300_loadsw(&b->pmic, 1, want_afe));
    bool afe, flash;
    DRV_TRY(npm1300_loadsw_status(&b->pmic, &afe, &flash));
    LOCK(b);
    b->afe_on = afe;
    b->flash_on = flash;
    UNLOCK(b);
    return DRV_OK;
}

static int battery(board_t *b, uint32_t now)
{
    if (b->batt_wait) { /* one tick after the start: 250 us per conversion (p.101) */
        npm1300_batt_t m;
        DRV_TRY(npm1300_measure_read(&b->pmic, &m));
        b->batt_wait = false;
        b->batt = m;
        int v = npm1300_percent(m.vbat_mv, m.ibat_ma);
        bool dock = b->vbus == BOARD_VBUS_PRESENT;
        if (!b->batt_valid)
            b->percent = v;
        else if (dock) /* while charging the number only rises, slowly */
            b->percent += v > b->percent;
        else if (v < b->percent) /* discharging: only falls */
            b->percent -= b->percent - v > 2 ? 2 : b->percent - v;
        if (dock && (m.status & NPM_CHG_COMPLETE))
            b->percent = 100;
        else if (dock && b->percent > 99)
            b->percent = 99;
        b->batt_valid = true;
    } else if (due(now, b->batt_at)) {
        DRV_TRY(npm1300_measure_start(&b->pmic));
        b->batt_wait = true;
        b->batt_at = now + BOARD_BATT_MS;
    }
    return DRV_OK;
}

static int pmic_start(board_t *b, uint32_t now)
{
    b->batt_wait = false;
    DRV_TRY(npm1300_irq_setup(&b->pmic)); /* first: from here a plug-in interrupts */
    DRV_TRY(npm1300_configure(&b->pmic));
    bool afe, flash;
    DRV_TRY(npm1300_loadsw_status(&b->pmic, &afe, &flash));
    {
        LOCK(b);
        b->afe_on = afe;
        b->flash_on = flash;
        UNLOCK(b);
    }
    DRV_TRY(supply(b, false));
    b->plugged = false;
    b->check_at = now + BOARD_CHECK_MS;
    b->batt_at = now;
    return vbus_poll(b, now);
}

static int pmic_run(board_t *b, uint32_t now)
{
    if (b->irq_pending || b->io.irq_line(b->io.ctx)) {
        b->irq_pending = false; /* before the read: a later interrupt sets it again */
        uint8_t ev;
        DRV_TRY(npm1300_events(&b->pmic, &ev));
        if (ev & 0x01)
            b->plugged = false; /* plugged in again: the input limit fell back */
    }
    DRV_TRY(vbus_poll(b, now));
    if (b->vbus == BOARD_VBUS_PRESENT && !b->plugged) {
        DRV_TRY(npm1300_vbus_limit(&b->pmic));
        b->plugged = true;
        b->batt_at = now;
    } else if (b->vbus == BOARD_VBUS_ABSENT) {
        b->plugged = false;
    }
    bool verify = due(now, b->check_at);
    DRV_TRY(supply(b, verify));
    if (verify) {
        b->check_at = now + BOARD_CHECK_MS;
        DRV_TRY(npm1300_check(&b->pmic)); /* a PMIC that lost its settings is set up again */
    }
    return battery(b, now);
}

static void pmic_lost(board_t *b, uint32_t now)
{
    LOCK(b);
    part_fail(&b->p_pmic, now);
    b->vbus = BOARD_VBUS_UNKNOWN;
    b->afe_on = b->flash_on = false;
    b->batt_valid = b->batt_wait = false;
    gate_locked(b, now);
    UNLOCK(b);
}

void board_tick(board_t *b, uint32_t now)
{
    if (b->p_pmic.ok) {
        if (pmic_run(b, now))
            pmic_lost(b, now);
        else if ((int32_t)(now - b->check_at) >= -BOARD_CHECK_MS / 2)
            b->p_pmic.fails = 0;
    } else if (due(now, b->p_pmic.retry_at)) {
        b->p_pmic.ok = true; /* so vbus_poll() below counts */
        if (pmic_start(b, now))
            pmic_lost(b, now);
    }
    board_gate(b, now);

    if (b->p_imu.ok) {
        float sum[3] = {0};
        int n = bmi270_read(&b->imu, sum);
        if (n > 0) {
            LOCK(b);
            if (b->acc_n > 1000) { /* nobody collects */
                b->acc_n = 0;
                memset(b->acc_sum, 0, sizeof b->acc_sum);
            }
            for (int k = 0; k < 3; k++)
                b->acc_sum[k] += sum[k];
            b->acc_n += n;
            UNLOCK(b);
            b->imu_at = now;
            b->p_imu.fails = 0;
        } else if (n < 0 || now - b->imu_at > BOARD_IMU_SILENT_MS) {
            part_fail(&b->p_imu, now);
        }
    } else if (due(now, b->p_imu.retry_at)) {
        if (bmi270_init(&b->imu)) {
            part_fail(&b->p_imu, now);
        } else {
            b->p_imu.ok = true;
            b->imu_at = now;
        }
    }

    {
        LOCK(b);
        if (b->vbus == BOARD_VBUS_PRESENT)
            b->warm = true, b->warm_at = now;
        else if (b->warm && now - b->warm_at >= BOARD_TEMP_SETTLE_MS)
            b->warm = false;
        UNLOCK(b);
    }
    if (b->p_temp.ok) {
        if (tmp117_tick(&b->temp, now))
            part_fail(&b->p_temp, now);
        else if (b->temp.have)
            b->p_temp.fails = 0;
    } else if (due(now, b->p_temp.retry_at)) {
        if (tmp117_init(&b->temp, now))
            part_fail(&b->p_temp, now);
        else
            b->p_temp.ok = true;
    }

    {
        LOCK(b);
        int mv = b->vbus == BOARD_VBUS_PRESENT ? 5000 : b->batt_valid ? b->batt.vbat_mv : 4200;
        haptic_tick(&b->haptic, now, b->p_pmic.ok, mv); /* no PMIC: state unknown, motor off */
        gate_locked(b, now);
        UNLOCK(b);
    }
}

int board_shutdown(board_t *b)
{
    {
        LOCK(b);
        b->boost_req = b->afe_req = false;
        b->flash_req = false;
        b->haptic.state = HAPTIC_IDLE;
        b->io.motor(b->io.ctx, 0);
        gate_locked(b, b->vbus_at); /* BOOST_EN low */
        UNLOCK(b);
    }
    if (!b->p_pmic.ok)
        return DRV_BUS;
    for (int led = 0; led < 3; led++)
        DRV_TRY(npm1300_led(&b->pmic, led, false));
    DRV_TRY(supply(b, false)); /* LOADSW2 then LOADSW1 off */
    return npm1300_ship(&b->pmic);
}
