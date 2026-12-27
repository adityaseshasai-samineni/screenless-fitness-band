/* SPDX-License-Identifier: Apache-2.0
 * src/band.c on a real recording (DaLiA S4: wrist green + acceleration at 32 Hz) against the chest-ECG heart rate.
 * Both light polarities. Reported as measured; the checks only catch a broken engine.
 * The recording has no DC level. "as the sensor" adds one (10000, an ASSUMPTION: about 0.4 % perfusion) so that
 * the contact gate runs; "as replayed" is what the firmware does with its built-in stream (no DC, no gate).
 * There is no reference for RMSSD. */
#include "band.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static band_t b;
/* SPC TEST_15: hard exercise from the start (125 Hz source, resampled to 32 Hz), both green channels. The gate needs one
 * still, periodic spell before it trusts a moving wrist: rest = 60 s of made-up pulse at the recording's first rate. */
static int exercise(bool rest) {
    static float in[20000][5], ref[1000];
    int n = 0, nref = 0;
    char line[200];
    FILE *f = fopen("data/spc_TEST_15_in.csv", "r");
    if (!f) {
        printf("  SKIPPED hard exercise: data/spc_TEST_15_in.csv is not in this repo (licence unclear, see data/README.md)\n");
        return 0;
    }
    if (!fgets(line, sizeof line, f))
        return 1;
    while (n < 20000 && fscanf(f, "%f,%f,%f,%f,%f", &in[n][0], &in[n][1], &in[n][2], &in[n][3], &in[n][4]) == 5)
        n++;
    fclose(f);
    f = fopen("data/spc_TEST_15_pycausal.csv", "r");
    if (!f || !fgets(line, sizeof line, f))
        return 1;
    while (nref < 1000 && fgets(line, sizeof line, f)) {
        float h, c;
        if (sscanf(line, "%f,%f,%f", &h, &c, &ref[nref]) == 3)
            nref++;
    }
    fclose(f);
    band_init(&b, 50);
    double e2 = 0;
    for (int i = 0; i < n; i++)
        e2 += in[i][0] * in[i][0];
    float rms = (float)sqrt(e2 / n);
    int pre = rest ? 60 * 32 : 0, w = 0, ok = 0, late = 0, late_ok = 0;
    double e_all = 0, e_ok = 0;
    for (int i = 0; i < pre + n; i++) {
        int j = i - pre;
        band_in_t s = {.t_ms = (uint32_t)((uint64_t)i * 1000 / 32), .acc = {0, 0, 1}, .flags = BAND_LIGHT | BAND_ACC | BAND_DC | BAND_TWO};
        if (j < 0)
            s.light2[0] = s.light2[1] = 250 * rms + rms * sinf(6.2831853f * ref[0] / 60 * i / 32); /* AC RMS 0.4 % of DC: an ASSUMPTION */
        else
            s.light2[0] = 250 * rms + in[j][0], s.light2[1] = 250 * rms + in[j][1], s.acc[0] = in[j][2], s.acc[1] = in[j][3], s.acc[2] = in[j][4];
        s.light = s.light2[0] + s.light2[1];
        unsigned o = band_push(&b, &s);
        if (!(o & BAND_OUT_WINDOW) || j < 255)
            continue;
        w = (j - 255) / 64;
        if (w >= nref)
            break;
        double e = fabs(b.win.hr - ref[w]);
        e_all += e;
        if (b.hr_ok)
            ok++, e_ok += e;
        if (w >= nref / 2)
            late++, late_ok += b.hr_ok;
    }
    printf("  hard exercise as the sensor, %s: %d windows, error %.2f bpm; let through %d (%.0f%%; second half %.0f%%), error %.2f bpm\n",
           rest ? "after a still minute " : "no still spell before", nref, e_all / nref, ok, 100.0 * ok / nref, 100.0 * late_ok / (late ? late : 1), ok ? e_ok / ok : 0);
    return rest && (ok < nref / 2 || e_ok / ok > 8);
}
int main(void) {
    static float in[40000][4], ref[1000];
    int n = 0, nref = 0;
    char line[200];
    FILE *f = fopen("data/dalia_S4_in.csv", "r");
    if (!f || !fgets(line, sizeof line, f))
        return 1;
    while (n < 40000 && fscanf(f, "%f,%f,%f,%f", &in[n][0], &in[n][1], &in[n][2], &in[n][3]) == 4)
        n++;
    fclose(f);
    f = fopen("data/dalia_S4_pycausal.csv", "r");
    if (!f || !fgets(line, sizeof line, f))
        return 1;
    while (nref < 1000 && fgets(line, sizeof line, f)) {
        float h, c;
        if (sscanf(line, "%f,%f,%f", &h, &c, &ref[nref]) == 3)
            nref++;
    }
    fclose(f);
    int bad = 0;
    for (int dc = 0; dc < 2; dc++)
        for (int sign = 1; sign >= -1; sign -= 2) {
            band_init(&b, 50);
            int w = 0, ok = 0, minutes = 0, hrv_ok = 0;
            double e_all = 0, e_ok = 0, e_hrv = 0, sum_ref = 0;
            int n_ref = 0;
            for (int i = 0; i < n; i++) {
                band_in_t s = {.t_ms = (uint32_t)((uint64_t)i * 1000 / 32), .light = (dc ? 1e4f : 0) + sign * in[i][0],
                               .acc = {in[i][1], in[i][2], in[i][3]}, .flags = (uint16_t)(BAND_LIGHT | BAND_ACC | (dc ? BAND_DC : 0))};
                unsigned o = band_push(&b, &s);
                if (o & BAND_OUT_WINDOW && w < nref) {
                    double e = fabs(b.win.hr - ref[w]);
                    e_all += e;
                    sum_ref += ref[w];
                    n_ref++;
                    if (b.hr_ok)
                        ok++, e_ok += e;
                    w++;
                }
                if (i && i % 1920 == 0) { /* lp0_hrv finishes its minute on the 1920th sample */
                    double m = n_ref ? sum_ref / n_ref : 0;
                    minutes++;
                    if (b.hrv.hr > 0)
                        hrv_ok++, e_hrv += fabs(b.hrv.hr - m);
                    sum_ref = 0, n_ref = 0;
                }
            }
            printf("  %s, polarity %+d: engine %d windows, error %.2f bpm; let through %d (%.0f%%), error %.2f bpm; HRV stage %d of %d minutes, mean HR error %.2f bpm\n",
                   dc ? "as the sensor" : "as replayed  ", sign, w, e_all / w, ok, 100.0 * ok / w, ok ? e_ok / ok : 0, hrv_ok, minutes,
                   hrv_ok ? e_hrv / hrv_ok : 0);
            if (w != nref || e_all / w > 15 || !ok || e_ok / ok > 8)
                bad++;
        }
    bad += exercise(false);
    bad += exercise(true);
    printf("recording: %d of 6 runs outside sanity limits\n", bad);
    return bad != 0;
}
