# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.28.0)
# BLE build (default): prj.conf + ble.conf.  Console-only build: -DBAND_CONSOLE=ON (no Bluetooth, runs fast).
# -DBAND_ADPD=ON adds the ADPD4101 I2C glue in place of the recorded stream.
if(BAND_CONSOLE)
  set(BAND_VARIANT console)
else()
  set(BAND_VARIANT ble)
endif()
set(CONF_FILE "prj.conf ${BAND_VARIANT}.conf")
if(BOARD MATCHES "^native_sim") # these options do not exist on a real board
  string(APPEND CONF_FILE " ${BAND_VARIANT}_sim.conf")
endif()
if(BAND_ADPD)
  set(EXTRA_CONF_FILE adpd.conf)
  if(BOARD MATCHES "^native_sim")
    set(EXTRA_DTC_OVERLAY_FILE adpd.overlay)
  endif()
endif()
# -DBAND_HW=ON: the board drivers (PMIC, accelerometer, thermometer, motor) instead of hw_stub.c. On native_sim it
# gets hw_sim.overlay; a real board brings its own devicetree nodes and sets CONFIG_BAND_HW in its defconfig.
if(BAND_HW)
  list(APPEND EXTRA_CONF_FILE hw.conf)
  if(BOARD MATCHES "^native_sim")
    list(APPEND EXTRA_CONF_FILE hw_sim.conf)
    list(APPEND EXTRA_DTC_OVERLAY_FILE hw_sim.overlay)
  endif()
endif()
list(APPEND BOARD_ROOT ${CMAKE_CURRENT_SOURCE_DIR}) # boards/diyband/band_a
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(band_fw)

set(PK lib/nsx-physiokit)
target_sources(app PRIVATE
  src/main.c src/band.c src/afe.c src/ble.c src/ble_policy.c src/store.c src/nor.c src/stream_data.c
  lib/hr/hr.c lib/loop0/lp0_core.c lib/loop0/lp0_health.c lib/loop0/lp0_raw.c
  ${PK}/src/pk_ppg.c ${PK}/src/pk_hrv.c ${PK}/src/pk_imu.c ${PK}/src/pk_math.c ${PK}/src/pk_filter.c)
target_sources_ifdef(CONFIG_BAND_AFE_ADPD4101 app PRIVATE drivers/adpd4101.c src/front.c)
if(CONFIG_BAND_HW)
  target_sources(app PRIVATE src/hw_zephyr.c src/board.c src/guard.c drivers/bmi270.c drivers/tmp117.c drivers/npm1300.c drivers/haptic.c)
  target_include_directories(app PRIVATE ${ZEPHYR_BASE}/drivers) # Bosch's configuration blob
  target_sources_ifdef(CONFIG_ARCH_POSIX app PRIVATE src/hw_sim.c)
else()
  target_sources(app PRIVATE src/hw_stub.c)
endif()
target_include_directories(app PRIVATE lib/hr lib/loop0 lib/arm_math ${PK}/includes-api drivers src)
target_compile_definitions(app PRIVATE HR_NCH=2) # two photodiode channels
