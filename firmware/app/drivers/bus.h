/* SPDX-License-Identifier: Apache-2.0
 * The only way the portable drivers reach the hardware: I2C callbacks and a delay. The address is bound by whoever
 * fills this in (from devicetree on the band, from the chip model in the host tests). */
#ifndef BAND_BUS_H
#define BAND_BUS_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int (*write)(void *ctx, const uint8_t *buf, size_t n); /* 0 = ok */
    int (*write_read)(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn);
    void (*sleep_us)(void *ctx, uint32_t us); /* at least this long */
    void *ctx;
} band_bus_t;

enum { DRV_OK = 0, DRV_BUS = -1, DRV_WRONG_CHIP = -2, DRV_NOT_SET = -3, DRV_TIMEOUT = -4 };
#define DRV_TRY(x)          \
    do {                    \
        int e_ = (x);       \
        if (e_)             \
            return e_;      \
    } while (0)
#endif
