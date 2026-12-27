/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Het Bhavsar, https://github.com/Het-Bhavsar/loop0
 * CHANGED for the DIY Band firmware (2026-12): 16 pages per block, block count at run time, magic SRW2. See NOTICE.md. */
/* Raw signals on flash: light, motion and ECG as measured, for research. Ours is a NOR chip behind the NAND-shaped interface.
 * Pages of 4 KB, each complete in itself, in a ring over all good blocks. Plain C, no OS calls. */
#pragma once
#include "lp0_core.h"
#ifndef LP0_RAW_BLOCKS
#define LP0_RAW_BLOCKS 224 /* most blocks: (16 MB - 2 MB) / 64 KB. The real count is lp0_nand_t.blocks */
#endif
#define LP0_RAW_PAGES 16
#define LP0_RAW_BYTES 4096
#define LP0_RAW_MAGIC 0x32575253u /* "SRW2": 32/32/256 Hz. "SRW1" pages (25/25/250 Hz) are not this format */
#define LP0_RAW_NONE 0xFFFFFFFFu
#define LP0_RAW_SCAN 32 /* blocks looked at per tick after a start: ready in under 3 s */
typedef struct {
    void *ctx;
    int (*read)(void *ctx, uint32_t page, uint16_t col, void *b, size_t n); /* negative = unreadable */
    int (*program)(void *ctx, uint32_t page, const void *b, size_t n);
    int (*erase)(void *ctx, uint32_t block);
    int (*bad)(void *ctx, uint32_t block); /* 1 bad, 0 good */
    int (*mark)(void *ctx, uint32_t block);
    uint32_t blocks; /* 2 .. LP0_RAW_BLOCKS */
} lp0_nand_t;
enum { LP0_RAW_OFF, LP0_RAW_SCANNING, LP0_RAW_READY, LP0_RAW_ERASING, LP0_RAW_DEAD };
typedef struct {
    uint8_t n;
    uint32_t t0, last;
    uint8_t d[128];
} lp0_raw_run_t;
struct lp0_raw {
    const lp0_nand_t *f;
    uint8_t state;
    uint32_t base[LP0_RAW_BLOCKS]; /* number of the first page in each block */
    uint8_t mark[(LP0_RAW_BLOCKS + 7) / 8], worn[(LP0_RAW_BLOCKS + 7) / 8];
    uint16_t blocks;
    uint32_t next, lost;
    uint16_t block, page, todo, bad;
    uint32_t epoch; /* unix time when the clock read 0 */
    uint16_t flags;
    uint32_t t0;
    uint16_t used;
    lp0_raw_run_t run[3];
    uint8_t buf[LP0_RAW_BYTES];
};
typedef struct lp0_raw lp0_raw_t;
void lp0_raw_open(lp0_raw_t *r, const lp0_nand_t *f); /* returns at once; lp0_raw_tick does the work */
void lp0_raw_tick(lp0_raw_t *r);                      /* every tick: looks through the chip, or erases, a little at a time */
/* light: 1 uint32; motion: 3 int16, 1/4096 g; ECG: 1 int16, microvolts. Kept in RAM until a page is full */
void lp0_raw_ppg(lp0_raw_t *r, uint32_t now_ms, uint32_t v);
void lp0_raw_acc(lp0_raw_t *r, uint32_t now_ms, float x_g, float y_g, float z_g);
void lp0_raw_ecg(lp0_raw_t *r, uint32_t now_ms, const int16_t *uv, int n);
void lp0_raw_reserve(lp0_raw_t *r, uint32_t pages); /* starts a new block (one erase, now) unless this one has room for `pages` */
void lp0_raw_flush(lp0_raw_t *r); /* writes what is in RAM: after an ECG, and on the charger */
void lp0_raw_clear(lp0_raw_t *r); /* old pages are gone at once; the chip is erased over the next ticks */
uint32_t lp0_raw_first(const lp0_raw_t *r);
/* bytes of page `seq`; returns its length, or -1 if it is missing or damaged */
int lp0_raw_length(lp0_raw_t *r, uint32_t seq);
int lp0_raw_get(lp0_raw_t *r, uint32_t seq, uint16_t off, void *b, size_t n);
uint32_t lp0_crc32(uint32_t c, const void *d, size_t n); /* as in zip files; start with 0 */
