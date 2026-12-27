# SPDX-License-Identifier: Apache-2.0
# Version B limits (band-hw/kicad-air/LAYOUT.md): 24 uF behind the LEDs allows 8 pulses per burst and, in float
# mode, 20 us pulses with at most 50 mA in total. drivers/adpd4101.h takes these as overridable macros.
# ADPD_BURSTS=2: when the signal is weak, a second burst 15.6 ms later (the capacitors have recharged), added up by
# the chip. Always on, it would cost about 40 % of the battery life (band-hw/power_budget.py).
zephyr_compile_definitions(ADPD_PULSES=8 ADPD_BURSTS=2 ADPD_FLOAT_LED_WIDTH=20 ADPD_FLOAT_TOTAL_MAX_MA=50
  HAPTIC_MAX_DUTY=50)
