/* SPDX-License-Identifier: Apache-2.0
 * native_sim only: the emulated I2C controller wants a device behind every child node. These are empty. */
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#define SIM_DEV(node) DEVICE_DT_DEFINE(node, NULL, NULL, NULL, NULL, POST_KERNEL, 90, NULL);
DT_FOREACH_STATUS_OKAY(diyband_npm1300, SIM_DEV)
DT_FOREACH_STATUS_OKAY(diyband_bmi270, SIM_DEV)
DT_FOREACH_STATUS_OKAY(diyband_tmp117, SIM_DEV)
