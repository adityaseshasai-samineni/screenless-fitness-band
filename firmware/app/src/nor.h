/* SPDX-License-Identifier: Apache-2.0
 * The raw log (lib/loop0/lp0_raw, written for NAND) on NOR flash: 4096-byte pages, 16 per 64 KB erase block,
 * no bad blocks. Portable; the flash itself is behind three calls. */
#ifndef BAND_NOR_H
#define BAND_NOR_H
#include <stddef.h>
#include <stdint.h>
#include "lp0_raw.h"
#define NOR_BLOCK ((uint32_t)LP0_RAW_PAGES * LP0_RAW_BYTES) /* 64 KB */
typedef struct {
    int (*read)(uint32_t a, void *b, size_t n);        /* addresses from the start of the raw area */
    int (*write)(uint32_t a, const void *b, size_t n); /* NOR program: only into erased bytes */
    int (*erase)(uint32_t a, size_t n);
    uint32_t size;                                     /* bytes; blocks = size / 64 KB */
} nor_t;
/* fills *nand so that lp0_raw_open(r, nand) runs on this NOR area */
void nor_nand(const nor_t *nor, lp0_nand_t *nand);
#endif
