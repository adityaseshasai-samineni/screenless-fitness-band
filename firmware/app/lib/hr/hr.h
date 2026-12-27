/*
 * hr.h - wrist-PPG heart-rate estimator (C99 port of band-algo/src/hr2.py, "v2").
 *
 * Pipeline (fs = 32 Hz, 8 s window = 256 samples, 2 s hop = 64 samples):
 *   per sample : 4th-order Butterworth band-pass 0.5-4 Hz on PPG + 3 accel axes,
 *                NLMS accel canceller (3 axes + |a|, 8 taps, mu = 0.015)
 *   per window : Hann + 1024-pt FFT (PPG and accel), accel-aware spectral suppression,
 *                emission on a 40..200 bpm / 1 bpm grid, resting-HR floor while moving,
 *                HMM forward filter (Laplacian jump kernel), logistic confidence.
 *
 * Portable C99, float32, no malloc, no globals: all state is in hr_t.
 * Build-time: -DHR_NCH=<1..3> number of PPG channels (default 1).
 */
#ifndef HR_H
#define HR_H

#include <stdbool.h>
#include <stdint.h>

#ifndef HR_NCH
#define HR_NCH 1
#endif

#define HR_FS      32
#define HR_WIN     256            /* 8 s */
#define HR_STEP    64             /* 2 s */
#define HR_NFFT    1024
#define HR_NBIN    (HR_NFFT / 2 + 1)
#define HR_NS      161            /* HR states 40..200 bpm */
#define HR_TAPS    8
#define HR_NIN     4              /* ax, ay, az, |a| */
#define HR_KLEN    61

typedef struct {
	float hr;        /* bpm (HMM MAP estimate, parabolic refined) */
	float conf;      /* ~ P(|err| < 5 bpm), 0..1 */
	float gate;      /* motion gate 0..1 (accel RMS / 0.05 g) */
	float m5;        /* posterior mass within +-5 bpm of the peak */
	float acc_rms;   /* band-passed accel RMS, g */
} hr_out_t;

typedef struct {
	/* streaming front end */
	bool  started;
	float bp_p[HR_NCH][2][2];          /* biquad states: PPG */
	float bp_a[3][2][2];               /* biquad states: accel */
	float hist[HR_NIN][HR_TAPS];       /* NLMS input delay lines (index 0 = oldest) */
	float w[HR_NCH][HR_NIN * HR_TAPS]; /* NLMS weights */
	float mmean;                       /* running mean of |a| */
	uint32_t mcnt;
	float xr[HR_NCH][HR_WIN];          /* NLMS residual ring (PPG cleaned) */
	float ar[3][HR_WIN];               /* band-passed accel ring */
	uint32_t n;                        /* samples pushed */
	/* tracker */
	float alpha[HR_NS];
	float rest;
	/* scratch (window processing) */
	float fft[2 * HR_NFFT];            /* interleaved re,im */
	float pa[HR_NBIN], pb[HR_NBIN];
	float A[HR_NBIN], wacc[HR_NBIN];
	float E[HR_NS];
} hr_t;

void hr_init(hr_t *s);

/* Push one sample (all channels at 32 Hz; accel in g). Returns true when a new
 * 2 s hop completed and *out was filled (first result after 8 s). */
bool hr_process_sample(hr_t *s, const float ppg[HR_NCH], const float acc[3], hr_out_t *out);

/* Run the window stage on the 256 most recent samples (called by process_sample). */
void hr_process_window(hr_t *s, hr_out_t *out);

/* Bytes of static state (sizeof(hr_t)) plus const tables are in flash. */
#endif
