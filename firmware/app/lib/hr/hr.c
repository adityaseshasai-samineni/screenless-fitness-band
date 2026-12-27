/* hr.c - see hr.h. Port of band-algo/src/hr.py + hr2.py (Cfg2 defaults, cad=False). */
#include "hr.h"
#include <math.h>
#include <string.h>

#define PI_F 3.14159265358979323846f

/* ---- constants (hr2.Cfg2 defaults) ---- */
#define NLMS_MU     0.015f
#define GAMMA       1.25f
#define JUMP_EPS    0.01f
#define ACC_G       0.35f
#define ACC_RMS_REF 0.05f
#define REST_INIT   65.0f
#define REST_TAU    0.05f
#define REST_OFF    8.0f
#define REST_PEN    0.1f
#define GATE_ON     0.5f
#define LO          16     /* int(0.5 / DF) */
#define HI          128    /* int(4.0 / DF) */
#define GRID0       40.0f
#define BPM_PER_BIN (60.0f * HR_FS / HR_NFFT)  /* 1.875 */

/* Butterworth band-pass sos (scipy butter(2,[.5,4],fs=32)) and sosfilt_zi (unit step) */
static const float SOS[2][5] = {
	{ 0.0783487803f, 0.156697561f, 0.0783487803f, -1.07722292f, 0.433237474f },
	{ 1.0f, -2.0f, 1.0f, -1.86769878f, 0.878637812f },
};
static const float ZI[2][2] = { { 0.801938604f, -0.303024703f }, { -0.880287384f, 0.880287384f } };

/* CALIB logistic: bias, m5, pk, ovl, ent, agree, gate */
static const float CALIB[7] = { -0.34f, 2.68f, 1.39f, -0.43f, -1.43f, 0.83f, -0.8f };

static const float CAD_H[5] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f };

/* ---- tables built at init (could be const in flash; 4 KB twiddle + 1 KB Hann + kernel) ---- */
static float tw[HR_NFFT];              /* cos,sin interleaved for k < 512 */
static float hann[HR_WIN];
static float kern[HR_KLEN];
static float gint_f[HR_NS];            /* fractional spectrum bin of each HR state */
static bool tables_ready;

static void build_tables(void)
{
	if (tables_ready) return;
	for (int k = 0; k < HR_NFFT / 2; k++) {
		double a = -2.0 * 3.14159265358979323846 * k / HR_NFFT;
		tw[2 * k] = (float)cos(a);
		tw[2 * k + 1] = (float)sin(a);
	}
	for (int i = 0; i < HR_WIN; i++)
		hann[i] = (float)(0.5 - 0.5 * cos(2.0 * 3.14159265358979323846 * i / (HR_WIN - 1)));
	double sum = 0;
	for (int d = -30; d <= 30; d++) { kern[d + 30] = (float)exp(-fabs((double)d) / 3.0); sum += (double)kern[d + 30]; }
	for (int i = 0; i < HR_KLEN; i++) kern[i] = (float)((double)kern[i] / sum);
	for (int i = 0; i < HR_NS; i++)
		gint_f[i] = (GRID0 + i) / BPM_PER_BIN;
	tables_ready = true;
}

void hr_init(hr_t *s)
{
	build_tables();
	memset(s, 0, sizeof(*s));
	for (int i = 0; i < HR_NS; i++) s->alpha[i] = 1.0f / HR_NS;
	s->rest = REST_INIT;
}

/* ---------------- streaming front end ---------------- */
static float biquad2(float st[2][2], float x)
{
	for (int k = 0; k < 2; k++) {
		const float *c = SOS[k];
		float y = c[0] * x + st[k][0];
		st[k][0] = c[1] * x - c[3] * y + st[k][1];
		st[k][1] = c[2] * x - c[4] * y;
		x = y;
	}
	return x;
}

static void bp_prime(float st[2][2], float x0)
{
	for (int k = 0; k < 2; k++) { st[k][0] = ZI[k][0] * x0; st[k][1] = ZI[k][1] * x0; }
}

bool hr_process_sample(hr_t *s, const float ppg[HR_NCH], const float acc[3], hr_out_t *out)
{
	if (!s->started) {
		for (int c = 0; c < HR_NCH; c++) bp_prime(s->bp_p[c], ppg[c]);
		for (int a = 0; a < 3; a++) bp_prime(s->bp_a[a], acc[a]);
		s->started = true;
	}
	float fa[3], fp[HR_NCH];
	for (int a = 0; a < 3; a++) fa[a] = biquad2(s->bp_a[a], acc[a]);
	for (int c = 0; c < HR_NCH; c++) fp[c] = biquad2(s->bp_p[c], ppg[c]);

	float m = sqrtf(fa[0] * fa[0] + fa[1] * fa[1] + fa[2] * fa[2]);
	/* running mean of |a| (python uses the whole-recording mean: non-causal); cap at ~2 min */
	if (s->mcnt < 4096) s->mcnt++;
	s->mmean += (m - s->mmean) / (float)s->mcnt;
	float in[HR_NIN] = { fa[0], fa[1], fa[2], m - s->mmean };

	for (int i = 0; i < HR_NIN; i++) {
		for (int j = 0; j < HR_TAPS - 1; j++) s->hist[i][j] = s->hist[i][j + 1];
		s->hist[i][HR_TAPS - 1] = in[i];
	}
	const float *u = &s->hist[0][0];
	float uu = 1e-3f;
	for (int j = 0; j < HR_NIN * HR_TAPS; j++) uu += u[j] * u[j];
	int slot = (int)(s->n & (HR_WIN - 1));
	for (int c = 0; c < HR_NCH; c++) {
		float *w = s->w[c];
		float y = 0;
		for (int j = 0; j < HR_NIN * HR_TAPS; j++) y += w[j] * u[j];
		float e = fp[c] - y;
		float g = NLMS_MU * e / uu;
		for (int j = 0; j < HR_NIN * HR_TAPS; j++) w[j] += g * u[j];
		s->xr[c][slot] = e;
	}
	for (int a = 0; a < 3; a++) s->ar[a][slot] = fa[a];
	s->n++;

	if (s->n >= HR_WIN && ((s->n - HR_WIN) % HR_STEP) == 0) {
		hr_process_window(s, out);
		return true;
	}
	return false;
}

/* ---------------- FFT: in-place radix-2 DIT, 1024-pt complex, interleaved ---------------- */
static void fft1024(float *d)
{
	const int N = HR_NFFT;
	for (int i = 1, j = 0; i < N; i++) {
		int bit = N >> 1;
		for (; j & bit; bit >>= 1) j ^= bit;
		j ^= bit;
		if (i < j) {
			float tr = d[2 * i], ti = d[2 * i + 1];
			d[2 * i] = d[2 * j]; d[2 * i + 1] = d[2 * j + 1];
			d[2 * j] = tr; d[2 * j + 1] = ti;
		}
	}
	for (int len = 2; len <= N; len <<= 1) {
		int half = len >> 1, step = N / len;
		for (int i = 0; i < N; i += len) {
			for (int k = 0; k < half; k++) {
				float wr = tw[2 * k * step], wi = tw[2 * k * step + 1];
				float *a = &d[2 * (i + k)], *b = &d[2 * (i + k + half)];
				float xr = b[0] * wr - b[1] * wi;
				float xi = b[0] * wi + b[1] * wr;
				b[0] = a[0] - xr; b[1] = a[1] - xi;
				a[0] += xr;       a[1] += xi;
			}
		}
	}
}

/* power spectra of two real windows (ring signals, zero-padded to NFFT) with one complex FFT.
 * ring==NULL for B -> only A. start = ring index of window start. */
static void spec_pair(hr_t *s, const float *ra, const float *rb, uint32_t start, float *pa, float *pb)
{
	float ma = 0, mb = 0;
	for (int j = 0; j < HR_WIN; j++) {
		ma += ra[(start + j) & (HR_WIN - 1)];
		if (rb) mb += rb[(start + j) & (HR_WIN - 1)];
	}
	ma /= HR_WIN; mb /= HR_WIN;
	float *d = s->fft;
	for (int j = 0; j < HR_WIN; j++) {
		d[2 * j] = (ra[(start + j) & (HR_WIN - 1)] - ma) * hann[j];
		d[2 * j + 1] = rb ? (rb[(start + j) & (HR_WIN - 1)] - mb) * hann[j] : 0.0f;
	}
	memset(&d[2 * HR_WIN], 0, sizeof(float) * 2 * (HR_NFFT - HR_WIN));
	fft1024(d);
	for (int k = 0; k < HR_NBIN; k++) {
		int km = (HR_NFFT - k) & (HR_NFFT - 1);
		float zr = d[2 * k], zi = d[2 * k + 1], mr = d[2 * km], mi = d[2 * km + 1];
		float xr = 0.5f * (zr + mr), xi = 0.5f * (zi - mi);
		pa[k] = xr * xr + xi * xi;
		if (rb) {
			float yr = 0.5f * (zi + mi), yi = -0.5f * (zr - mr);
			pb[k] = yr * yr + yi * yi;
		}
	}
}

static float parab(const float *S, int n, int k)
{
	if (k >= 1 && k < n - 1 && S[k - 1] > 0 && S[k + 1] > 0) {
		float a = S[k - 1], b = S[k], c = S[k + 1];
		float d = a - 2 * b + c;
		if (d != 0) return k + 0.5f * (a - c) / d;
	}
	return (float)k;
}

/* ---------------- window stage ---------------- */
void hr_process_window(hr_t *s, hr_out_t *out)
{
	uint32_t start = (s->n - HR_WIN) & (HR_WIN - 1);
	float *A = s->A;
	memset(A, 0, sizeof(s->A));
	memset(s->E, 0, sizeof(s->E));

	/* accel band-passed RMS (python: sqrt(mean(fa_w**2) * 3)) */
	float ss = 0;
	for (int a = 0; a < 3; a++)
		for (int j = 0; j < HR_WIN; j++) { float v = s->ar[a][j]; ss += v * v; }
	float acc_rms = sqrtf(ss / (3.0f * HR_WIN) * 3.0f);
	float gate = acc_rms / ACC_RMS_REF; if (gate > 1.0f) gate = 1.0f;
	float cadbpm = 0;

	const float *sig[3 + HR_NCH];
	for (int a = 0; a < 3; a++) sig[a] = s->ar[a];
	for (int c = 0; c < HR_NCH; c++) sig[3 + c] = s->xr[c];
	const int nsig = 3 + HR_NCH;
	bool fin = false;

	for (int i = 0; i < nsig; i += 2) {
		bool pair = (i + 1 < nsig);
		spec_pair(s, sig[i], pair ? sig[i + 1] : NULL, start, s->pa, s->pb);
		for (int t = 0; t < (pair ? 2 : 1); t++) {
			float *P = t ? s->pb : s->pa;
			int idx = i + t;
			if (idx < 3) {
				for (int k = 0; k < HR_NBIN; k++) A[k] += P[k];
				continue;
			}
			if (!fin) {
				/* smooth A (3-tap boxcar, zero edges), normalise, build suppression weights */
				float prev = 0;
				for (int k = 0; k < HR_NBIN; k++) {
					float cur = A[k], nxt = (k + 1 < HR_NBIN) ? A[k + 1] : 0.0f;
					A[k] = (prev + cur + nxt) * (1.0f / 3.0f);
					prev = cur;
				}
				float amax = 0; int kc = LO;
				for (int k = LO; k < HI; k++) if (A[k] > amax) { amax = A[k]; kc = k; }
				float inv = 1.0f / (amax + 1e-12f);
				for (int k = 0; k < HR_NBIN; k++) {
					float an = A[k] * inv;
					float h2 = 0;
					if ((k & 1) == 0 && k >= 2 * LO && k < 2 * (HI / 2)) h2 = A[k / 2] * inv;
					s->wacc[k] = 1.0f - ACC_G * gate * (an > h2 ? an : h2);
				}
				if (gate > 0.3f) cadbpm = parab(A, HR_NBIN, kc) * BPM_PER_BIN;
				fin = true;
			}
			/* emission for this PPG channel */
			float band = 1e-12f;
			for (int k = 0; k < HR_NBIN; k++) P[k] *= s->wacc[k];
			for (int k = LO; k < HI; k++) band += P[k];
			float invb = 1.0f / (band * HR_NCH);
			for (int g = 0; g < HR_NS; g++) {
				float f = gint_f[g];
				int k0 = (int)f; float fr = f - k0;
				s->E[g] += (P[k0] + fr * (P[k0 + 1] - P[k0])) * invb;
			}
		}
	}

	float *E = s->E;
	float emax = 0, esum = 0; int kk = 0;
	for (int g = 0; g < HR_NS; g++) { esum += E[g]; if (E[g] > emax) { emax = E[g]; kk = g; } }
	float einv = 1.0f / (emax + 1e-12f);

	float L[HR_NS];
	for (int g = 0; g < HR_NS; g++) {
		L[g] = powf(E[g] * einv + 0.02f, GAMMA);
		if (gate > GATE_ON) {
			float x = (GRID0 + g - s->rest - REST_OFF) / 3.0f;
			L[g] *= REST_PEN + (1.0f - REST_PEN) / (1.0f + expf(-x));
		}
	}
	/* HMM forward step: alpha' ~ (K * alpha) * L, 'same' convolution with zero padding */
	float post[HR_NS], psum = 0;
	for (int g = 0; g < HR_NS; g++) {
		float acc = 0;
		int j0 = g - 30; if (j0 < 0) j0 = 0;
		int j1 = g + 30; if (j1 > HR_NS - 1) j1 = HR_NS - 1;
		for (int j = j0; j <= j1; j++) acc += s->alpha[j] * kern[g - j + 30];
		acc = (1.0f - JUMP_EPS) * acc + JUMP_EPS / HR_NS;
		post[g] = acc * L[g];
		psum += post[g];
	}
	float pinv = 1.0f / psum;
	int k = 0; float pmax = -1;
	for (int g = 0; g < HR_NS; g++) {
		post[g] *= pinv; s->alpha[g] = post[g];
		if (post[g] > pmax) { pmax = post[g]; k = g; }
	}
	float hr = GRID0 + k;
	if (k > 0 && k < HR_NS - 1 && post[k - 1] > 0 && post[k + 1] > 0) {
		float a = logf(post[k - 1]), b = logf(post[k]), c = logf(post[k + 1]);
		float d = a - 2 * b + c;
		if (d < 0) hr += 0.5f * (a - c) / d;
	}
	float m5 = 0;
	for (int g = (k - 5 > 0 ? k - 5 : 0); g <= k + 5 && g < HR_NS; g++) m5 += post[g];
	if (gate < 0.15f && m5 > 0.7f) s->rest += REST_TAU * (hr - s->rest);

	/* features */
	float pk = 0;
	for (int g = (kk - 3 > 0 ? kk - 3 : 0); g <= kk + 3 && g < HR_NS; g++) pk += E[g];
	pk /= (esum + 1e-12f);
	float ovl = 0;
	if (cadbpm != 0.0f) {
		float best = 0;
		for (int h = 0; h < 5; h++) {
			float z = ((GRID0 + k) - CAD_H[h] * cadbpm) / 6.0f;
			float v = expf(-0.5f * z * z);
			if (v > best) best = v;
		}
		ovl = gate * best;
	}
	float ent = 0;
	for (int g = 0; g < HR_NS; g++) ent -= post[g] * logf(post[g] + 1e-12f);
	ent /= logf((float)HR_NS);
	float agree = fabsf((GRID0 + kk) - hr) < 6.0f ? 1.0f : 0.0f;

	float z = CALIB[0] + CALIB[1] * m5 + CALIB[2] * pk + CALIB[3] * ovl + CALIB[4] * ent
	        + CALIB[5] * agree + CALIB[6] * gate;
	out->hr = hr;
	out->conf = 1.0f / (1.0f + expf(-z));
	out->gate = gate;
	out->m5 = m5;
	out->acc_rms = acc_rms;
}
