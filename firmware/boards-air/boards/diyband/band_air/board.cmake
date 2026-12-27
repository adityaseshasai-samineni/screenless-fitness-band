# SPDX-License-Identifier: Apache-2.0
# SWD on test points TP2 (SWDIO), TP3 (SWDCLK), TP4 (nRESET). Never tried on hardware.
board_runner_args(jlink "--device=nRF54L15_M33" "--speed=4000")
include(${ZEPHYR_BASE}/boards/common/nrfutil.board.cmake)
include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
