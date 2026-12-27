/* SPDX-License-Identifier: Apache-2.0
 * Nordic nPM1300 PMIC: charger, VBUS, system monitor ADC, load switches, LED sinks, ship mode, interrupt pin.
 * Plain C, no OS calls. "p.N" = PDF page of datasheets/npm1300/nPM1300_PS_v1.1.pdf. Never run on silicon.
 * Registers have a 16-bit address (bank, offset) and 8 bits of data (p.121). The chip has NO identification
 * register: "is it an nPM1300" is judged by written settings reading back. */
#ifndef BAND_NPM1300_H
#define BAND_NPM1300_H
#include "bus.h"
#include <stdbool.h>

#define NPM1300_ADDR 0x6B

/* banks (p.23, 36, 87, 101, 76, 82, 118, 123) */
enum { NPM_MAIN = 0x00, NPM_VBUSIN = 0x02, NPM_BCHG = 0x03, NPM_ADC = 0x05, NPM_GPIO = 0x06, NPM_LDSW = 0x08,
       NPM_LEDDRV = 0x0A, NPM_SHIP = 0x0B };

/* charger settings, from band-hw/DESIGN.md section 2.4 and the cell datasheet (EEMB LP502030) */
typedef struct {
    uint16_t charge_ma;  /* 32..800 in 2 mA steps */
    uint16_t vterm_mv;   /* 4000..4450 in 50 mV steps */
    uint16_t vterm_warm_mv;
    uint16_t ntc_cold, ntc_cool, ntc_warm, ntc_hot; /* threshold codes, 10 kohm thermistor (p.30 Table 13) */
    uint16_t ntc_beta;   /* for the temperature read back */
    uint16_t vbus_ma;    /* 100 or 500 */
} npm1300_charge_t;
/* 124 mA, 4.20 V (4.10 V warm), no charging below 0 or above 45 degC, cooler rate below 10 degC, 500 mA input */
#define NPM1300_BAND_CHARGE {124, 4200, 4100, 749, 658, 337, 337, 3380, 500}

typedef struct {
    band_bus_t bus;
    npm1300_charge_t chg;
} npm1300_t;

typedef struct {
    uint16_t vbat_mv;
    int16_t batt_c10;  /* NTC, 0.1 degC */
    int16_t ibat_ma;   /* + charging, - discharging; rough */
    bool ibat_ok;
    uint8_t status, error; /* BCHGCHARGESTATUS, BCHGERRREASON (p.45) */
} npm1300_batt_t;
#define NPM_CHG_BATTERY 0x01
#define NPM_CHG_COMPLETE 0x02

int npm1300_irq_setup(npm1300_t *d);  /* GPIO1 as interrupt output, VBUS detect / remove events only */
int npm1300_configure(npm1300_t *d);  /* charger, input limit, load switches, LEDs; every setting read back */
int npm1300_check(npm1300_t *d);      /* are the settings still there? */
int npm1300_events(npm1300_t *d, uint8_t *vbus_events); /* read and clear the VBUS events */
int npm1300_vbus(npm1300_t *d, bool *present); /* true if anything says VBUS is there */
int npm1300_vbus_limit(npm1300_t *d); /* again after every plug-in: it falls back to 100 mA (p.21) */
int npm1300_loadsw(npm1300_t *d, int sw /* 1 or 2 */, bool on);
int npm1300_loadsw_status(npm1300_t *d, bool *sw1, bool *sw2);
int npm1300_led(npm1300_t *d, int led /* 0..2 */, bool on);
int npm1300_measure_start(npm1300_t *d);                    /* VBAT (+IBAT) and NTC; results 2 ms later */
int npm1300_measure_read(npm1300_t *d, npm1300_batt_t *b);
int npm1300_ship(npm1300_t *d);       /* refuses (DRV_NOT_SET) with VBUS present */

int npm1300_percent(uint16_t vbat_mv, int ibat_ma);    /* rough, from voltage alone */
#endif
