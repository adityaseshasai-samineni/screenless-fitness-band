/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/storage/flash_map.h>
#include "store.h"
#include "hw.h"
#include "afe.h"
#include "nor.h"
#include "quiet.h"

static const struct flash_area *log_fa, *raw_fa;
static lp0_log_t logbook;
static lp0_raw_t raw;
static lp0_nand_t nand;
static bool log_ok, raw_ok;

/* Programs start right after a measurement, one 256-byte flash page at a time, so that none runs during the next. */
#define PROG 256u
static int prog(const struct flash_area *fa, uint32_t a, const uint8_t *b, size_t n)
{
    while (n) {
        size_t k = PROG - (fa->fa_off + a) % PROG;
        if (k > n)
            k = n;
        uint32_t us = afe_quiet_us(QUIET_FLASH_US);
        if (us)
            k_usleep(us);
        int e = flash_area_write(fa, a, b, k);
        if (e)
            return e;
        a += k, b += k, n -= k;
    }
    return 0;
}
static int l_read(uint32_t a, void *b, size_t n) { return flash_area_read(log_fa, a, b, n); }
static int l_write(uint32_t a, const void *b, size_t n) { return prog(log_fa, a, b, n); }
static int erase(const struct flash_area *fa, uint32_t a, size_t n)
{
    hw_erase_begin(); /* not while the motor runs */
    int e = flash_area_erase(fa, a, n);
    hw_erase_end();
    return e;
}
static int l_erase(uint32_t a) { return erase(log_fa, a, 4096); }
static lp0_flash_t log_flash = {l_read, l_write, l_erase, 0, 4096};

static int r_read(uint32_t a, void *b, size_t n) { return flash_area_read(raw_fa, a, b, n); }
static int r_write(uint32_t a, const void *b, size_t n) { return prog(raw_fa, a, b, n); }
static int r_erase(uint32_t a, size_t n) { return erase(raw_fa, a, n); }
static nor_t nor = {r_read, r_write, r_erase, 0};

int store_init(void)
{
    int e = flash_area_open(PARTITION_ID(band_log), &log_fa);
    if (!e) {
        log_flash.size = log_fa->fa_size;
        e = lp0_log_open(&logbook, &log_flash);
        log_ok = e == 0;
    }
    if (!flash_area_open(PARTITION_ID(band_raw), &raw_fa)) {
        nor.size = raw_fa->fa_size;
        nor_nand(&nor, &nand);
        lp0_raw_open(&raw, &nand); /* returns at once; lp0_raw_tick scans */
        raw_ok = true;
    }
    return e;
}
lp0_log_t *store_log(void) { return log_ok ? &logbook : NULL; }
lp0_raw_t *store_raw(void) { return raw_ok ? &raw : NULL; }
