/* SPDX-License-Identifier: Apache-2.0 */
#include "nor.h"
static int n_read(void *c, uint32_t page, uint16_t col, void *b, size_t n)
{
    const nor_t *f = c;
    return f->read(page * LP0_RAW_BYTES + col, b, n) ? -1 : 0;
}
static int n_program(void *c, uint32_t page, const void *b, size_t n)
{
    const nor_t *f = c;
    return f->write(page * LP0_RAW_BYTES, b, n) ? -1 : 0;
}
static int n_erase(void *c, uint32_t block)
{
    const nor_t *f = c;
    return f->erase(block * NOR_BLOCK, NOR_BLOCK) ? -1 : 0;
}
static int n_bad(void *c, uint32_t block)
{
    (void)c, (void)block;
    return 0;
}
static int n_mark(void *c, uint32_t block)
{
    (void)c, (void)block;
    return 0;
}
void nor_nand(const nor_t *nor, lp0_nand_t *nand)
{
    uint32_t blocks = nor->size / NOR_BLOCK;
    *nand = (lp0_nand_t){(void *)nor, n_read, n_program, n_erase, n_bad, n_mark,
                         blocks > LP0_RAW_BLOCKS ? LP0_RAW_BLOCKS : blocks};
}
