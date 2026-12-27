/* SPDX-License-Identifier: Apache-2.0 */
#include "bmi270.h"
#include <string.h>

enum { CHIP_ID = 0x00, INTERNAL_STATUS = 0x21, FIFO_LENGTH_0 = 0x24, FIFO_DATA = 0x26, ACC_CONF = 0x40,
       ACC_RANGE = 0x41, FIFO_WTM_0 = 0x46, FIFO_CONFIG_0 = 0x48, FIFO_CONFIG_1 = 0x49, INT1_IO_CTRL = 0x53,
       INT_MAP_DATA = 0x58, INIT_CTRL = 0x59, INIT_ADDR_0 = 0x5B, INIT_DATA = 0x5E, PWR_CONF = 0x7C,
       PWR_CTRL = 0x7D, CMD = 0x7E }; /* p.75-121 */
#define ID 0x24           /* p.75 */
#define SOFTRESET 0xB6    /* p.121 */
#define FIFO_FLUSH 0xB0
#define CHUNK 32          /* bytes of configuration per write; even (INIT_ADDR counts 16-bit words) */
#define FRAME 6           /* headerless, accelerometer only: x, y, z, low byte first (p.36) */
#define WRITE_US 1000u    /* after a write with advanced power save on: at least 450 us (p.26) */

static int wr(bmi270_t *d, uint8_t reg, const uint8_t *v, size_t n)
{
    uint8_t b[1 + CHUNK];
    b[0] = reg;
    memcpy(b + 1, v, n);
    int e = d->bus.write(d->bus.ctx, b, n + 1) ? DRV_BUS : DRV_OK;
    d->bus.sleep_us(d->bus.ctx, 2); /* normal mode: 2 us idle after a write (p.133) */
    return e;
}
static int wr1(bmi270_t *d, uint8_t reg, uint8_t v) { return wr(d, reg, &v, 1); }
static int rd(bmi270_t *d, uint8_t reg, uint8_t *v, size_t n)
{
    return d->bus.write_read(d->bus.ctx, &reg, 1, v, n) ? DRV_BUS : DRV_OK;
}
static int set(bmi270_t *d, uint8_t reg, uint8_t v)
{
    uint8_t back;
    DRV_TRY(wr1(d, reg, v));
    DRV_TRY(rd(d, reg, &back, 1));
    return back == v ? DRV_OK : DRV_NOT_SET;
}

int bmi270_init(bmi270_t *d)
{
    uint8_t v = 0;
    int e = DRV_BUS;
    for (int i = 0; i < 3 && (e || v != ID); i++) { /* the first access after power-up may be lost */
        d->bus.sleep_us(d->bus.ctx, 1000);
        e = rd(d, CHIP_ID, &v, 1);
    }
    if (e)
        return e;
    if (v != ID)
        return DRV_WRONG_CHIP;
    DRV_TRY(wr1(d, CMD, SOFTRESET));
    d->bus.sleep_us(d->bus.ctx, 2000);
    DRV_TRY(wr1(d, PWR_CONF, 0x00)); /* advanced power save off (p.26) */
    d->bus.sleep_us(d->bus.ctx, WRITE_US);
    DRV_TRY(wr1(d, INIT_CTRL, 0x00));
    for (size_t at = 0; at < d->cfg_len; at += CHUNK) {
        size_t n = d->cfg_len - at < CHUNK ? d->cfg_len - at : CHUNK;
        uint8_t addr[2] = {(uint8_t)((at / 2) & 0x0F), (uint8_t)((at / 2) >> 4)}; /* p.112-113 */
        DRV_TRY(wr(d, INIT_ADDR_0, addr, 2));
        DRV_TRY(wr(d, INIT_DATA, d->cfg + at, n));
    }
    DRV_TRY(wr1(d, INIT_CTRL, 0x01));
    v = 0;
    for (int i = 0; i < 10 && (v & 0x0F) != 1; i++) { /* init_ok within 20 ms (p.26) */
        d->bus.sleep_us(d->bus.ctx, 5000);
        DRV_TRY(rd(d, INTERNAL_STATUS, &v, 1));
    }
    if ((v & 0x0F) != 1)
        return DRV_TIMEOUT;
    DRV_TRY(set(d, ACC_CONF, 0x08));      /* 100 Hz, no averaging, power-optimised (p.100) */
    DRV_TRY(set(d, ACC_RANGE, 0x02));     /* +-8 g (p.102) */
    DRV_TRY(set(d, FIFO_WTM_0, FRAME));   /* watermark one frame: lets the FIFO be read in low power (p.41) */
    DRV_TRY(set(d, FIFO_WTM_0 + 1, 0));
    DRV_TRY(set(d, FIFO_CONFIG_0, 0x00)); /* overwrite the oldest, no sensor-time frame (p.105) */
    DRV_TRY(set(d, FIFO_CONFIG_1, 0x40)); /* accelerometer, headerless (p.106) */
    DRV_TRY(set(d, INT1_IO_CTRL, 0x0A));  /* INT1 push-pull, active high (p.109) */
    DRV_TRY(set(d, INT_MAP_DATA, 0x02));  /* FIFO watermark on INT1 (p.112) */
    DRV_TRY(set(d, PWR_CTRL, 0x04));      /* accelerometer only (p.120) */
    DRV_TRY(wr1(d, CMD, FIFO_FLUSH));
    DRV_TRY(wr1(d, PWR_CONF, 0x03));      /* advanced power save, FIFO self wake-up (p.119) */
    d->bus.sleep_us(d->bus.ctx, WRITE_US);
    return DRV_OK;
}

int bmi270_read(bmi270_t *d, float sum[3])
{
    uint8_t b[BMI270_MAX_FRAMES * FRAME];
    DRV_TRY(rd(d, FIFO_LENGTH_0, b, 2));
    unsigned len = (unsigned)(b[1] & 0x3F) << 8 | b[0];
    unsigned n = len / FRAME;
    if (!n)
        return 0;
    if (n > BMI270_MAX_FRAMES) { /* the reader stalled: old data, throw it away */
        DRV_TRY(wr1(d, CMD, FIFO_FLUSH));
        d->bus.sleep_us(d->bus.ctx, WRITE_US);
        return 0;
    }
    DRV_TRY(rd(d, FIFO_DATA, b, n * FRAME)); /* one burst (p.41) */
    int used = 0;
    for (unsigned i = 0; i < n; i++) {
        int16_t c[3];
        for (int k = 0; k < 3; k++)
            c[k] = (int16_t)(b[i * FRAME + 2 * k] | b[i * FRAME + 2 * k + 1] << 8);
        if (c[0] == INT16_MIN) /* over-read marker (p.38) */
            continue;
        for (int k = 0; k < 3; k++) {
            int a = d->axis[k];
            sum[k] += (float)(a < 0 ? -c[-a - 1] : c[a - 1]) / BMI270_LSB_PER_G;
        }
        used++;
    }
    return used;
}
