#!/usr/bin/env python3
"""
Average-current / battery-life model for the DIY screenless fitness band.
numpy only.  Run:  python3 power_budget.py

Every number carries a tag:
  [DS p.N]  = read from the maker's datasheet (PDF page N, not printed page)
  [EST]     = my engineering estimate (no datasheet number exists) -> verify on bench
  [DS-fig]  = read off a datasheet graph by eye (+-10 %)

All loads on the 1.8 V rail are computed in uA @1.8 V, then referred to the battery
through the nPM1300 buck efficiency curve; LED anode current is referred through the
TPS61299 boost; motor / RGB LED sit directly on VSYS (~= VBAT); PCM + self discharge
are battery-side.
"""
import numpy as np

VBAT = 3.8            # V, mean cell voltage over discharge (4.2 -> 3.0 V cutoff)  [EST]
V18 = 1.8
VLED = 4.0            # V, TPS61299 VSEL = 22.6 kOhm -> 4.0 V [DS tps61299 p.14 Table 7-1]

# ---------------------------------------------------------------- converters
# nPM1300 BUCK1, 1.8 V out, VBAT=3.8 V, hysteretic/auto mode. Read off Fig.28 [DS-fig npm1300 p.58]
_iout_uA = np.array([0.1, 0.3, 1, 3, 10, 30, 100, 1000, 10000, 30000])
_eff     = np.array([0.22, 0.42, 0.59, 0.72, 0.82, 0.85, 0.86, 0.87, 0.89, 0.90])


def eta_buck(i_uA):
    return float(np.interp(np.log10(max(i_uA, 0.1)), np.log10(_iout_uA), _eff))


NPM_EXTRA_UA = 0.5    # [EST] nPM1300 misc (ADC timer, load-switch bias, GPIO) on top of the
                      # buck's own Iq already inside the efficiency curve. Table 4 (npm1300 p.16):
                      # IQ_BAT = 0.8 uA typ @25C, rises to ~1.3-1.8 uA at 33-40 C junction [DS-fig p.16]
ETA_BOOST = 0.88      # [EST] TPS61299 Vin 3.8 -> 4.0 V, tens of uA avg: cover page "91 % @ 10 uA, 3.6->5 V"
                      # [DS tps61299 p.1]; derated for pulsed (CVLED-fed) load and pass-through region
BOOST_IQ_UA = 0.095   # [DS tps61299 p.6] IQ into VOUT 95 nA typ (enabled, no load)
BOOST_SD_UA = 0.06    # [DS tps61299 p.6] shutdown 60 nA (non-A, true shutdown)

# ------------------------------------------------------------- nRF52840 @1.8 V
# OPS_2017 numbers are for LDO mode (VDD 3 V) unless "DCDC"; LDO-mode current is independent of VDD
# because REG1 is a series regulator -> use LDO figures at 1.8 V directly.  On-chip DC/DC at 1.8 V
# only gains ~ (1.3/1.8)/0.9 = 0.8x. Whether the Holyiot module carries the DC/DC inductors is UNKNOWN.
DCDC = False          # set True once module schematic confirms L/C for DCC
DCDC_FACTOR = 0.80    # [EST]
def nrf(i):           # scale an LDO-mode current
    return i * (DCDC_FACTOR if DCDC else 1.0)

NRF = dict(
    sleep_base_uA = 0.7,     # [DS nrf OPS p.139] I_ON,NV System ON base, no RAM retention
    ram_uA_per_4k = 0.03,    # [DS p.139] I_RAM 30 nA / 4 KB section
    ram_kb        = 128,     # [EST] RAM kept powered (FW decides)
    rtc_uA        = 0.1,     # [DS nrf OPS p.312 IRTC 0.1 uA]
    lfxo_uA       = 0.23,    # [DS p.151 I_LFXO]  (32 kHz xtal assumed on module: P0.00/P0.01 not broken out)
    cpu_mA        = 6.5,     # [DS p.19 I_DDFLASHCACHE 6.5 mA, 64 MHz CoreMark, LDO]
    tx0_mA        = 10.2,    # [DS p.288 I_TX,0dBm (LDO)]
    rx_mA         = 10.3,    # [DS p.288 I_RX,1M (LDO)]
    rxstart_mA    = 6.7,     # [DS p.288 I_START,RX,1M (LDO)]
)

def nrf_sleep_uA():
    n = NRF
    return nrf(n['sleep_base_uA'] + n['ram_uA_per_4k'] * n['ram_kb'] / 4 + n['rtc_uA'] + n['lfxo_uA'])


def ble_conn_event_uC():
    """charge of one empty connection event, uC (= mA*ms).   [EST] timings, DS currents"""
    n = NRF
    q = 0.4 * 0.4                      # HFXO start 0.4 ms @ ~0.4 mA (I_START_X32M ~0.36 mA, p.150)
    q += 0.13 * n['rxstart_mA']        # RX ramp
    q += 0.128 * n['rx_mA']            # RX 128 us (empty PDU @1M)
    q += 0.15 * 3.0                    # T_IFS (idle, HFXO+radio on) [EST 3 mA]
    q += 0.13 * n['rxstart_mA']        # TX ramp
    q += 0.128 * n['tx0_mA']           # TX
    q += 0.5 * n['cpu_mA']             # stack + app 0.5 ms [EST]
    q += 0.3 * 3.0                     # tail
    return nrf(q)


def ble_adv_event_uC():
    n = NRF
    per_ch = 0.13 * n['rxstart_mA'] + 0.376 * n['tx0_mA']   # ~376 us ADV_IND (31 B)  [EST]
    return nrf(3 * per_ch + 0.4 * n['cpu_mA'] + 0.4 * 0.4)


# ------------------------------------------------------------------ ADPD4101
ADPD = dict(
    standby_uA     = 0.20,   # [DS adpd p.3 Table 2 I_VDD_STANDBY]
    ref_vdd_uA     = 10.0,   # [DS p.3] 10 uA @ 75 dB SNR, 25 Hz, 1 slot, 1 MHz LF osc
    # SNR ~82 dB (needed for PPG w/ motion) costs ~2.5x AFE current: 36 uW@78 dB .. 70 uW@82 dB ..
    # 100 uW@85 dB at CTR=150, VLED=4 V  [DS-fig adpd p.13 Fig.11]
    afe_fixed_uA   = 6.0,    # [EST] osc+bias that does not scale with pulses
    afe_per_slot_uA= 19.0,   # [EST] per 25 Hz slot at ~82 dB (-> 25 uA single slot)
    # LED anode current for 1 slot @25 Hz, CTR_ref=150 nA/mA, 82 dB, VLED=4 V:
    # Fig.11 total 70 uW minus AFE (25 uA*1.8 V = 45 uW) = 25 uW /4 V = 6.3 uA
    led_ref_uA     = 6.3,    # [DS-fig p.13, derived]
    ctr_ref        = 150.0,  # nA/mA [DS p.13 Fig.11 caption]
    ecg_afe_uA     = 100.0,  # [EST] 300 Hz sleep-float ECG, 1 ch (datasheet gives no number)
)
# Effective CTR (nA of PD current per mA of LED current, all 4 PDs summed) on DARK skin.  [EST]
# Datasheet reference points are 100 nA/mA (Table 2) and 150 nA/mA (Fig 11), i.e. 'typical' skin
# on a 7 mm2 PD (UG-1795 p.1).  We assume 4 x 3.27 mm2 (=13 mm2, 1.9x area, SFH2703 p.5) but
# melanin cuts green return ~4-5x -> ~30 nA/mA.  Red/IR penetrate better -> higher CTR.
CTR_DARK = dict(green=30.0, red=75.0, ir=100.0)


def adpd_uA(slots, odr_hz, ctr_scale=1.0):
    """slots: dict colour->duty (fraction of time that slot runs). returns (vdd_uA, led_anode_uA)"""
    a = ADPD
    n_active = sum(1 for d in slots.values() if d > 0)
    if n_active == 0:
        return a['standby_uA'], 0.0
    # AFE: fixed part while any slot runs + per-slot part weighted by duty
    vdd = a['afe_fixed_uA'] * max(slots.values()) + sum(a['afe_per_slot_uA'] * (odr_hz / 25.0) * d for d in slots.values())
    vdd += a['standby_uA'] * (1 - max(slots.values()))
    led = sum(a['led_ref_uA'] * (a['ctr_ref'] / (CTR_DARK[c] * ctr_scale)) * (odr_hz / 25.0) * d
              for c, d in slots.items())
    return vdd, led


# ------------------------------------------------------------------- others
BMI = dict(
    susp_uA   = 3.5,   # [DS bmi270 p.11 A+G suspend]
    lp25_uA   = 10.0,  # [DS p.11 Aonly low-power 25 Hz]
    feat_uA   = 3.0,   # [DS p.11 advanced features (step counter) ~3 uA]
    norm100_uA= 50.0,  # [EST] acc-only normal mode ~100 Hz for motion-artifact reference during workouts
)
TMP = dict(active_uA=135.0, t_conv_ms=15.5*8, sd_uA=0.15)   # [DS tmp117 p.6] 135 uA active, 8 avg, 150 nA shutdown
FLASH = dict(dpd_uA=1.0, prog_mA=15.0, tpp_ms=0.8, erase_mA=15.0, tse_ms=45.0, ls_leak_uA=0.1)
# [DS w25q128jw p.62 ICC2 1 uA typ (10 max), ICC1 STANDBY 10 uA typ(!), ICC5/6 15 mA; p.65 tPP 0.8 ms, tSE 45 ms typ]
# gated by nPM1300 LOADSW2 -> ~0 uA when off (load-switch leakage not specified: [EST] 0.1 uA)
MOTOR_mA = 75.0     # [EST] 8-10 mm coin ERM at 3.0-3.7 V (verify against chosen part's datasheet)
RGB_mA   = 5.0      # [DS npm1300 p.81 Table 25] I_LED = 5 mA sink per colour, on/off only (no PWM)
PCM_uA   = 3.0      # [DS battery p.7] PCM current consumption 3 uA typ / 7 uA max
SELFDIS_PCT_MONTH = 3.0   # [EST] Li-poly; spec only floors it: >=4.5 h@0.2C after 28 d i.e. >=~90 % [DS battery p.5 5.1.5]
LEAK_UA  = 0.3      # [EST] TVS/ESD diode leakage, pad leakage, pull-ups (I2C idle)
USABLE_FRAC = 0.90  # [EST] age/temperature/PCM-cutoff (3.0 V +-0.1 [DS p.7]) derate

# ---------------------------------------------------------------- scenarios
# Radio, as the firmware does it (firmware/app/src/ble_policy.h, 2 Jan 2027). Connected and idle: 180-210 ms with
# peripheral latency 4, so one event every 0.9-1.05 s (1.05 used). Not connected: advertising every 1.0225 s (30-60 ms
# for the first 30 s after boot / disconnect, neglected here). The standard Heart Rate notifications keep the idle link;
# downloads (inside sync_s) and loop0's live stream use 15-30 ms, and a live stream left on is NOT in these days:
# at 30 ms it costs about 110 uA more at the battery (band-hw/sim/POWER_PROFILER.md).
SCEN = {
 "light": dict(
    desc="spot HR by day (10 % duty), continuous green at night, no workout",
    sleep_h=8.0, workout_h=0.0,
    awake_green=0.10, sleep_green=1.0, sleep_red_ir=0.0,
    ble_ci_s=1.05, adv_frac=0.05, adv_int_s=1.0225, sync_s=30,
    ecg_n=0, buzz_n=10, buzz_s=0.5, rgb_n=20, flash_kB=20),
 "typical": dict(
    desc="25 Hz green 24 h, red/IR 10 % of night, 45 min workout @100 Hz",
    sleep_h=8.0, workout_h=0.75,
    awake_green=1.0, sleep_green=1.0, sleep_red_ir=0.10,
    ble_ci_s=1.05, adv_frac=0.05, adv_int_s=1.0225, sync_s=60,
    ecg_n=2, buzz_n=30, buzz_s=0.5, rgb_n=60, flash_kB=150),
 "heavy": dict(
    desc="2 h workout/day @100 Hz, red/IR 25 % of night, live HR (standard profile), 6 ECG",
    sleep_h=8.0, workout_h=2.0,
    awake_green=1.0, sleep_green=1.0, sleep_red_ir=0.25,
    ble_ci_s=1.05, adv_frac=0.10, adv_int_s=1.0225, sync_s=180,
    ecg_n=6, buzz_n=100, buzz_s=0.6, rgb_n=200, flash_kB=1500),
}

ECG_S = 30.0


def day_budget(s, ctr_scale=1.0):
    """returns dict subsystem -> average uA referred to the BATTERY (24 h mean), plus breakdown notes"""
    H = 24.0
    sleep_h, wk_h = s['sleep_h'], s['workout_h']
    awake_h = H - sleep_h - wk_h

    # ---- ADPD (vdd on 1.8 V rail, led at anode) time-weighted
    segs = [
        (awake_h, {'green': s['awake_green']}, 25.0),
        (sleep_h, {'green': s['sleep_green'], 'red': s['sleep_red_ir'], 'ir': s['sleep_red_ir']}, 25.0),
        (wk_h,    {'green': 1.0}, 100.0),
    ]
    adpd_vdd = adpd_led = 0.0
    ppg_cpu = 0.0
    for h, slots, odr in segs:
        v, l = adpd_uA(slots, odr, ctr_scale)
        adpd_vdd += v * h / H
        adpd_led += l * h / H
        # CPU/I2C cost of FIFO reads + HR algorithm, scales with sample rate & slots (see docstring) [EST]
        duty = max(slots.values()); nsl = sum(1 for d in slots.values() if d > 0)
        ppg_cpu += nrf(13.7) * (odr / 25.0) ** 0.9 * (1 + 0.5 * (nsl - 1)) * duty * h / H
    # ECG spot checks
    ecg_h = s['ecg_n'] * ECG_S / 3600.0
    adpd_vdd += ADPD['ecg_afe_uA'] * ecg_h / H
    ppg_cpu += nrf(100.0) * ecg_h / H                         # [EST] streaming 300 Hz

    # ---- nRF52840
    sleep_uA = nrf_sleep_uA()
    ble_conn = ble_conn_event_uC() / s['ble_ci_s'] * (1 - s['adv_frac'])
    ble_adv  = ble_adv_event_uC() / s['adv_int_s'] * s['adv_frac']
    sync_uA  = nrf((0.4 * 10.2 + 0.5 * 6.5) * 1000) * s['sync_s'] / 86400.0   # ~7.4 mA avg while syncing [EST]
    nrf_total = sleep_uA + ble_conn + ble_adv + sync_uA + ppg_cpu
    # BMI270 interrupt service, TMP117 read, nPM1300 poll (SoC/charger) CPU wake-ups [EST]
    nrf_total += nrf(6.5e3 * 0.3e-3) * (1/10 + 1/60 + 1/60)     # ~0.3 ms each @ 6.5 mA at 0.1/0.017/0.017 Hz

    # ---- BMI270
    imu = BMI['lp25_uA'] + BMI['feat_uA']
    imu = (imu * (H - wk_h) + (BMI['norm100_uA'] + BMI['feat_uA']) * wk_h) / H

    # ---- TMP117 (1 one-shot / min, 8 avg)
    tmp = TMP['sd_uA'] + TMP['active_uA'] * TMP['t_conv_ms'] / 60000.0

    # ---- flash, gated: power-up 2 ms + prog + erase
    pages = s['flash_kB'] * 1024 / 256.0
    sectors = s['flash_kB'] / 4.0
    q_flash_uC = pages * FLASH['prog_mA'] * FLASH['tpp_ms'] + sectors * FLASH['erase_mA'] * FLASH['tse_ms']
    flash = q_flash_uC / 86400.0 + FLASH['ls_leak_uA']

    # ---- rail sum -> battery
    i18 = adpd_vdd + nrf_total + imu + tmp + flash + LEAK_UA           # uA at 1.8 V
    eta = eta_buck(i18)
    buck_in = i18 * V18 / (VBAT * eta) + NPM_EXTRA_UA
    # boost
    boost_in = adpd_led * VLED / (VBAT * ETA_BOOST) + BOOST_IQ_UA * (1 if adpd_led > 0 else 0)
    # R29/R30 (680 k, IR cathodes to GND, added 2 Jan 2027): about 3.4 V across each while the boost is on
    boost_on = (awake_h * s['awake_green'] + sleep_h * max(s['sleep_green'], s['sleep_red_ir']) + wk_h) / H
    ir_bleed = 2 * 3.4 / 0.68 * boost_on * VLED / (VBAT * ETA_BOOST)    # uA at the battery [EST]
    # direct VSYS loads
    motor = MOTOR_mA * 1000 * s['buzz_n'] * s['buzz_s'] / 86400.0
    rgb = RGB_mA * 1000 * 1.5 * 0.1 * s['rgb_n'] / 86400.0              # avg 1.5 colours on, 100 ms [EST]
    pcm = PCM_uA
    selfd = 250e3 * SELFDIS_PCT_MONTH / 100.0 / (30 * 24)               # uA, for 250 mAh; scaled later
    out = {
        "nRF52840 (sleep+RAM+RTC)": sleep_uA * V18 / (VBAT * eta),
        "nRF BLE conn+adv+sync":     (ble_conn + ble_adv + sync_uA) * V18 / (VBAT * eta),
        "nRF PPG/IMU/ECG CPU+I2C":   (ppg_cpu + nrf(6.5e3*0.3e-3)*(1/10+1/60+1/60)) * V18 / (VBAT * eta),
        "ADPD4101 AFE (1.8 V)":      adpd_vdd * V18 / (VBAT * eta),
        "LED via TPS61299":          boost_in,
        "IR pin resistors R29/R30":  ir_bleed,
        "BMI270":                    imu * V18 / (VBAT * eta),
        "TMP117":                    tmp * V18 / (VBAT * eta),
        "Flash W25Q128JW (gated)":   flash * V18 / (VBAT * eta),
        "board leakage/TVS":         LEAK_UA * V18 / (VBAT * eta),
        "nPM1300 Iq/overheads":      NPM_EXTRA_UA + (i18 * V18 / (VBAT * eta) - i18 * V18 / VBAT),
        "Motor (ERM)":               motor,
        "RGB LED":                   rgb,
        "Battery PCM":               pcm,
        "Cell self-discharge":       selfd,
    }
    return out, dict(i18=i18, eta=eta, adpd_led=adpd_led, adpd_vdd=adpd_vdd)


def life_days(total_uA, cap_mAh, selfdis_in_total_for_mAh=250.0):
    # self-discharge scales with capacity: rescale that line
    return cap_mAh * USABLE_FRAC * 1000.0 / total_uA / 24.0


def report(ctr_scale=1.0, quiet=False):
    rows = {}
    for name, s in SCEN.items():
        out, meta = day_budget(s, ctr_scale)
        tot250 = sum(out.values())
        sd = out["Cell self-discharge"]
        tot290 = tot250 - sd + sd * 290.0 / 250.0
        rows[name] = (out, meta, tot250, tot290)
    return rows


def main():
    global DCDC
    print(__doc__.split("Every number")[0].strip().splitlines()[0])
    print("DC/DC for nRF:", DCDC, "(LDO-mode numbers).  CTR_dark (nA/mA):", CTR_DARK)
    print("Boost anode %.1f V, Vbat(avg) %.1f V, usable fraction %.2f\n" % (VLED, VBAT, USABLE_FRAC))
    rows = report()
    names = list(next(iter(rows.values()))[0].keys())
    print("%-28s" % "uA @ battery (24 h mean)" + "".join("%12s" % k for k in rows))
    for n in names:
        print("%-28s" % n + "".join("%12.1f" % rows[k][0][n] for k in rows))
    print("%-28s" % "TOTAL (250 mAh cell)" + "".join("%12.1f" % rows[k][2] for k in rows))
    print("%-28s" % "TOTAL (290 mAh LiHV)" + "".join("%12.1f" % rows[k][3] for k in rows))
    print()
    print("%-28s" % "Battery life, 250 mAh [d]" + "".join("%12.1f" % life_days(rows[k][2], 250) for k in rows))
    print("%-28s" % "Battery life, 290 mAh [d]" + "".join("%12.1f" % life_days(rows[k][3], 290) for k in rows))
    print("%-28s" % "  (ideal 100 % cap, 250) [d]" + "".join("%12.1f" % (250e3 / rows[k][2] / 24) for k in rows))
    # "reality factor": firmware/radio retries, phone connection-parameter negotiation, I2C re-tries etc.
    # typically cost 1.5-2x the datasheet-derived active currents. Apply to everything except
    # PCM, self-discharge, motor, RGB. [EST]
    fixed = ("Battery PCM", "Cell self-discharge", "Motor (ERM)", "RGB LED")
    for fac in (1.5, 2.0):
        line = "%-28s" % ("Practical x%.1f on active [d]" % fac)
        for k in rows:
            o = rows[k][0]
            t = sum(v if n in fixed else v * fac for n, v in o.items())
            line += "%12.1f" % life_days(t, 250)
        print(line)
    print()
    for k, (o, m, t, t2) in rows.items():
        print("[%s] %s" % (k, SCEN[k]['desc']))
        print("    1.8 V rail load %.0f uA, buck eff %.0f %%, ADPD VDD %.1f uA, LED anode avg %.1f uA" %
              (m['i18'], 100 * m['eta'], m['adpd_vdd'], m['adpd_led']))
    print("\nSensitivity: days @250 mAh vs dark-skin optical penalty (CTR multiplier on all colours)")
    print("%-14s" % "CTR x" + "".join("%12s" % k for k in SCEN))
    for cs in (2.0, 1.0, 0.5, 0.25):
        r = report(cs)
        print("%-14s" % ("%.2f (grn %.0f)" % (cs, CTR_DARK['green'] * cs)) + "".join("%12.1f" % life_days(r[k][2], 250) for k in SCEN))
    DCDC = True
    r = report()
    print("\nIf module has DC/DC (nRF factor %.2f):  " % DCDC_FACTOR + "  ".join("%s %.1f d" % (k, life_days(r[k][2], 250)) for k in SCEN))
    DCDC = False
    # LED-limited check: boost input current cap and CVLED sizing (ADPD Eq.1, adpd p.17)
    print("\nCVLED sizing, ADPD Eq.(1): C = t_pw*I_max / (VLED_min - (VFB_max + Vcomp))   [DS adpd p.17]")
    vled_min = VLED * 0.98            # [DS tps61299 p.6 VOUT accuracy +-2 %]
    for lbl, t_us, i_ma, vfb in (("2 green @100 mA, 3 us, 1 pulse", 3, 200, 3.3),
                                 ("2 green @ 50 mA, 20 us float pulse", 20, 100, 3.1),
                                 ("IR 2x@100 mA, 3 us", 3, 200, 1.6)):
        c = t_us * 1e-6 * i_ma * 1e-3 / (vled_min - (vfb + 0.3))
        print("  %-38s C_min = %5.2f uF, x8 pulses margin = %5.1f uF, /0.5 X5R derate = %5.1f uF" % (lbl, c * 1e6, 8 * c * 1e6, 16 * c * 1e6))
    print("  VFB_max of SFH7016 green @100 mA is read from OSRAM graph only roughly (3.3 V assumed [EST]); Vcomp 0.3 V [DS adpd p.13 Fig.6]")


# ------------------------------------------------- what the present firmware really asks of the LEDs
# The model above sizes the light from a datasheet curve (82 dB). The firmware instead raises the LED current until
# the signal fills a quarter of the ADC range, and measures green at 32 Hz all day, workouts included. LED averages
# below: band-fw/app/test/test_adpd4101.c ("LED charge"), driver against the chip model, 16 pulses of 2 us per sample.
FW_LED_UA = {100: 45.0, 50: 93.0, 30: 151.0, 20: 203.0, 10: 203.0}   # by CTR (nA/mA) of the skin; 30 = our dark-skin guess
FW_WAKE_US = 24   # precondition 8 + LED offset 16, once per burst [DS adpd p.28]
FW_PULSE_US = 10      # period of one pulse: 2 + 2 x 3 + 2 channels x 1 [DS p.29]


def fw_life(cap_mAh, pulses, bursts, ctr=30, factor=1.0, scen="typical"):
    out, meta = day_budget(SCEN[scen])
    led = FW_LED_UA[ctr] * pulses * bursts / 16.0
    on_us = bursts * (FW_WAKE_US + pulses * FW_PULSE_US)
    afe = ADPD['afe_fixed_uA'] + ADPD['afe_per_slot_uA'] * (32 / 25.0) * on_us / (FW_WAKE_US + 16 * FW_PULSE_US)  # [EST]
    out["LED via TPS61299"] = led * VLED / (VBAT * ETA_BOOST) + BOOST_IQ_UA
    out["ADPD4101 AFE (1.8 V)"] = afe * V18 / (VBAT * meta['eta'])
    out["Cell self-discharge"] *= cap_mAh / 250.0
    fixed = ("Battery PCM", "Cell self-discharge", "Motor (ERM)", "RGB LED")
    tot = sum(v if n in fixed else v * factor for n, v in out.items())
    return life_days(tot, cap_mAh), led


def fw_report():
    print("\nWith the light the FIRMWARE uses (green 32 Hz all day), typical day, days per charge  [EST]")
    print("%-36s%6s%10s%8s%8s%8s" % ("", "CTR", "LED uA", "model", "x1.5", "x2"))
    for lbl, cap, p, b in (("version A 250 mAh, 1 x 16 pulses", 250, 16, 1), ("Air 40 mAh, 1 x 8 pulses", 40, 8, 1),
                           ("Air 40 mAh, 2 x 8 always", 40, 8, 2), ("Air 34.5 mAh, 1 x 8 pulses", 34.5, 8, 1), ("Air 34.5 mAh, 2 x 8 always", 34.5, 8, 2)):
        # the firmware uses the second burst only below a CTR of about 19 (ADPD_BURSTS in adpd4101.h)
        for ctr in (100, 30, 10):
            r = [fw_life(cap, p, b, ctr, k) for k in (1.0, 1.5, 2.0)]
            print("%-36s%6d%10.0f%8.1f%8.1f%8.1f" % (lbl, ctr, r[0][1], r[0][0], r[1][0], r[2][0]))


if __name__ == "__main__":
    main()
    fw_report()
