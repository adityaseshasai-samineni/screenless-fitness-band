#define _POSIX_C_SOURCE 200809L
/* Host test: run the C estimator on a CSV recording and compare per-window HR with hr2.py output.
 * usage: test_hr <in.csv> <py.csv> [tol_bpm]   (build with -DHR_NCH=<channels in csv>)
 * exit 0 iff >= 95 % of windows agree within tol (default 1 bpm). */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "hr.h"

int main(int argc, char **argv)
{
	if (argc < 3) return 2;
	double tol = argc > 3 ? atof(argv[3]) : 1.0;
	FILE *f = fopen(argv[1], "r"), *g = fopen(argv[2], "r");
	if (!f || !g) { perror("open"); return 2; }
	char line[512];
	if (!fgets(line, sizeof line, f) || !fgets(line, sizeof line, g)) return 2;
	static hr_t st;
	hr_init(&st);
	enum { MAXW = 4096 };
	static double chr[MAXW], cc[MAXW]; int nw = 0;
	struct timespec t0, t1; double tproc = 0;
	while (fgets(line, sizeof line, f)) {
		float v[HR_NCH + 3]; char *p = line;
		for (int i = 0; i < HR_NCH + 3; i++) { v[i] = strtof(p, &p); if (*p == ',') p++; }
		hr_out_t o;
		clock_gettime(CLOCK_MONOTONIC, &t0);
		bool r = hr_process_sample(&st, v, v + HR_NCH, &o);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		tproc += (t1.tv_sec - t0.tv_sec) + 1e-9 * (t1.tv_nsec - t0.tv_nsec);
		if (r && nw < MAXW) { chr[nw] = o.hr; cc[nw] = o.conf; nw++; }
	}
	int n = 0, ok = 0, okc = 0, ok2 = 0; double maxd = 0, sumd = 0, maxdc = 0;
	while (fgets(line, sizeof line, g) && n < nw) {
		double ph, pc; sscanf(line, "%lf,%lf", &ph, &pc);
		double d = fabs(ph - chr[n]);
		if (d <= tol) ok++;
		if (d <= 2 * tol) ok2++;
		if (fabs(pc - cc[n]) <= 0.05) okc++;
		if (d > maxd) maxd = d;
		double dc = fabs(pc - cc[n]); if (dc > maxdc) maxdc = dc;
		sumd += d; n++;
	}
	double pct = 100.0 * ok / n;
	printf("%s: windows C=%d py=%d | HR within %.1f bpm: %d/%d = %.1f%% (within %.0f: %.1f%%) | mean|d|=%.3f max|d|=%.2f bpm | conf within 0.05: %.1f%% (max %.3f) | host time %.2f us/sample avg\n",
	       argv[1], nw, n, tol, ok, n, pct, 2 * tol, 100.0 * ok2 / n, sumd / n, maxd, 100.0 * okc / n, maxdc,
	       1e6 * tproc / (1.0 * (nw * HR_STEP + HR_WIN)));
	return (pct >= 95.0 && nw == n) ? 0 : 1;
}
