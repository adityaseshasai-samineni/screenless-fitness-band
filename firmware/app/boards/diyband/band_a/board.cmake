# SPDX-License-Identifier: Apache-2.0
# SWD on the pogo pads / test points.
board_runner_args(nrfutil "--softreset")
board_runner_args(pyocd "--target=nrf52840")
include(${ZEPHYR_BASE}/boards/common/nrfutil.board.cmake)
include(${ZEPHYR_BASE}/boards/common/pyocd.board.cmake)
