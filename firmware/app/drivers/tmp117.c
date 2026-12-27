/* SPDX-License-Identifier: Apache-2.0 */
#include "tmp117.h"

enum { TEMP = 0x00, CONFIG = 0x01, DEVICE_ID = 0x0F }; /* p.25-26 */
#define ONE_SHOT 0x0C20 /* MOD = 11, AVG = 01 (8 conversions) (p.27) */
#define SHUTDOWN 0x0420 /* MOD = 01 */
#define SOFT_RESET 0x0002
#define DATA_READY 0x2000

static int wr(tmp117_t *d, uint8_t reg, uint16_t v)
{
    uint8_t b[3] = {reg, (uint8_t)(v >> 8), (uint8_t)v};
    return d->bus.write(d->bus.ctx, b, 3) ? DRV_BUS : DRV_OK;
}
static int rd(tmp117_t *d, uint8_t reg, uint16_t *v)
{
    uint8_t b[2];
    if (d->bus.write_read(d->bus.ctx, &reg, 1, b, 2))
        return DRV_BUS;
    *v = (uint16_t)(b[0] << 8 | b[1]);
    return DRV_OK;
}

int tmp117_init(tmp117_t *d, uint32_t now)
{
    uint16_t id;
    d->busy = d->have = false;
    d->started = now - TMP117_PERIOD_MS; /* convert at the first tick */
    DRV_TRY(rd(d, DEVICE_ID, &id));
    if ((id & 0x0FFF) != 0x117) /* bits 15:12 are the revision */
        return DRV_WRONG_CHIP;
    DRV_TRY(wr(d, CONFIG, SOFT_RESET));
    d->bus.sleep_us(d->bus.ctx, 2000); /* reset 2 ms (p.27), EEPROM load 1.5 ms (p.22) */
    return wr(d, CONFIG, SHUTDOWN);
}

static int step(tmp117_t *d, uint32_t now)
{
    if (!d->busy) {
        if (now - d->started < TMP117_PERIOD_MS)
            return DRV_OK;
        DRV_TRY(wr(d, CONFIG, ONE_SHOT));
        d->started = now;
        d->busy = true;
        return DRV_OK;
    }
    if (now - d->started < TMP117_WAIT_MS)
        return DRV_OK;
    uint16_t cfg, raw;
    DRV_TRY(rd(d, CONFIG, &cfg)); /* reading it clears Data_Ready (p.27): the result is then in TEMP */
    if (!(cfg & DATA_READY))
        return now - d->started > TMP117_GIVE_UP_MS ? DRV_TIMEOUT : DRV_OK;
    DRV_TRY(rd(d, TEMP, &raw));
    if (raw == 0x8000) /* the reset value: no conversion (p.25) */
        return DRV_TIMEOUT;
    int32_t x = (int32_t)(int16_t)raw * 100; /* 7.8125 m degC per LSB = 100/128 of 0.01 degC */
    d->c100 = (int16_t)((x + (x < 0 ? -64 : 64)) / 128);
    d->at = now;
    d->have = true;
    d->busy = false;
    return DRV_OK;
}

int tmp117_tick(tmp117_t *d, uint32_t now)
{
    int e = step(d, now);
    if (e)
        d->have = d->busy = false;
    return e;
}

bool tmp117_get(const tmp117_t *d, uint32_t now, int16_t *c100)
{
    if (!d->have || now - d->at > TMP117_STALE_MS)
        return false;
    *c100 = d->c100;
    return true;
}
