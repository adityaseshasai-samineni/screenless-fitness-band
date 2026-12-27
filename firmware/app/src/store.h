/* SPDX-License-Identifier: Apache-2.0
 * W25Q128 (16 MB NOR): first 2 MB minute log, the rest raw log. In native_sim, two small partitions of the
 * flash simulator (boards/native_sim_native_64.overlay). */
#ifndef BAND_STORE_H
#define BAND_STORE_H
#include "lp0_core.h"
#include "lp0_raw.h"
int store_init(void);
lp0_log_t *store_log(void); /* NULL = not available */
lp0_raw_t *store_raw(void);
#endif
