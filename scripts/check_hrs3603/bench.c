/*
 * HRS3603 heart-rate benchmark: synthetic PPG + accelerometer with known heart rate, run through
 * the old estimator (autocorrelation, median of 3, "stable" confidence; old_estimator.inc) and the
 * new spectral one (drivers/hrm/hrs3603_alg.c), sample for sample on the same streams.
 *
 * Also replays a recorded CSV (bench <file.csv>): columns t_s,ppg[,ax,ay,az[,ref_bpm]] with the
 * real timestamps; the sample rate is measured from them (see docs in reports/HRS3603_HR.md).
 *
 * Synthetic data proves the algorithms handle the modelled effects (harmonics, motion at known
 * cadences, noise, drops, DC steps); it does not prove accuracy on a wrist. Real recordings with a
 * reference (chest strap) do.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define CLIP(n, lo, hi) ((n) < (lo) ? (lo) : ((n) > (hi) ? (hi) : (n)))
#include "old_estimator.inc"
#include "hrs3603_alg_src.inc"

/* ---------- old estimator wrapper, as the driver ran it ---------- */
typedef struct {
  float ring[HRS3603_WINDOW];
  int head, count, samples;
  uint8_t hist[3], hlen;
  float fs;
} Old;

static int old_push(Old *o, int32_t raw, uint8_t *bpm, uint8_t *conf) {
  o->ring[o->head] = (float)raw;
  o->head = (o->head + 1) % HRS3603_WINDOW;
  if (o->count < (int)HRS3603_WINDOW) o->count++;
  o->samples++;
  int every = (int)(o->fs + 0.5f);
  if (o->count < (int)HRS3603_WINDOW || o->samples % every) return 0;
  float ord[HRS3603_WINDOW];
  for (int i = 0; i < (int)HRS3603_WINDOW; i++) ord[i] = o->ring[(o->head + i) % HRS3603_WINDOW];
  uint8_t c;
  uint8_t v = old_bpm(ord, HRS3603_WINDOW, o->fs, &c);
  if (v) {
    if (o->hlen == 3) { memmove(o->hist, o->hist + 1, 2); o->hlen--; }
    o->hist[o->hlen++] = v;
  }
  if (!o->hlen) return 0;
  uint8_t h[3]; memcpy(h, o->hist, o->hlen);
  for (int i = 0; i < o->hlen; i++) for (int j = i + 1; j < o->hlen; j++) if (h[j] < h[i]) { uint8_t t = h[i]; h[i] = h[j]; h[j] = t; }
  *bpm = h[o->hlen >> 1];
  *conf = (o->hlen == 3 && h[2] - h[0] <= 6) ? (uint8_t)MAX(c, 90 + MIN(10, c >> 3)) : (uint8_t)MIN(c, 85);
  return 1;
}

/* ---------- synthetic signal ---------- */
static uint32_t s_rng;
static float frand(void) { s_rng = s_rng * 1664525u + 1013904223u; return (float)(s_rng >> 8) / 16777216.0f; }
static float gauss(void) { float u = frand() + 1e-7f, v = frand(); return sqrtf(-2 * logf(u)) * cosf(6.2831853f * v); }

typedef struct {
  const char *name;
  float hr0, hr1;       /* BPM at start and end (linear), or hr1 < 0: ramp up then back */
  float dicrotic;       /* 2nd-peak amplitude relative to systolic (harmonic content) */
  float ac;             /* pulse amplitude, counts */
  float noise;          /* white noise sigma, counts */
  float cadence;        /* steps per minute, 0: still */
  float motion_ac;      /* motion artifact amplitude in the PPG, counts */
  float drop;           /* fraction of samples lost (removed from the stream) */
  float invalid;        /* fraction of samples delivered as 0 (invalid FIFO entries) */
  float dc_steps;       /* DC steps per minute (driver offset changes) */
  int contact;          /* 0: watch off/poor contact: no pulse */
  float gate;           /* pass limit for the new estimator: max MAE, or (no contact) max % confident */
  float settle;         /* baseline settling after the start (skin, LED), counts; 2.5 s time constant */
  float first_gate;     /* pass limit for the first rate shown: worst error over the seeds (0: none) */
} Scenario;

typedef struct { double abs_err; int n, within5, wrong_conf, outputs, seconds; double acq; int acq_done, acq_n; double sq; } Metric;

static float hr_at(const Scenario *s, float t, float dur) {
  if (s->hr1 < 0) { float h = (t < dur / 2) ? t / (dur / 2) : (dur - t) / (dur / 2); return s->hr0 + (-s->hr1 - s->hr0) * h; }
  return s->hr0 + (s->hr1 - s->hr0) * t / dur;
}

static void metric_add(Metric *m, double t, int bpm, int conf, double ref, int report) {
  m->seconds++;
  if (!report || bpm == 0) return;
  m->outputs++;
  double e = fabs(bpm - ref);
  if (t >= 15.0) { m->abs_err += e; m->sq += e * e; m->n++; if (e <= 5) m->within5++; }
  if (conf >= 70 && e > 10) m->wrong_conf++;
  if (!m->acq_done && e <= 5) { m->acq += t; m->acq_done = 1; m->acq_n++; }
}

static int run(const Scenario *s, int seeds, float fs, float dur) {
  Metric mo = {0}, mn = {0};
  int contact_conf_old = 0, contact_conf_new = 0;
  float first_err = 0, first_t = 0, first_bpm = 0;
  for (int seed = 1; seed <= seeds; seed++) {
    s_rng = (uint32_t)seed * 2654435761u;
    static HrsAlg a;
    hrs_alg_init(&a, fs);
    Old o = {.fs = fs};
    float phase = 0, jitter = 0, dc = 300000, wander = frand() * 6.28f;
    double next_report = 1.0;
    mo.acq_done = mn.acq_done = 0;
    int lastb_o = 0, lastc_o = 0, lastb_n = 0, lastc_n = 0, shown = 0;
    for (int i = 0; i < (int)(dur * fs); i++) {
      float t = i / fs, hr = hr_at(s, t, dur);
      jitter = 0.98f * jitter + 0.02f * gauss();                    /* HRV */
      phase += hr / 60.0f * (1 + 0.03f * jitter) / fs;
      float ph = phase - floorf(phase), per = 60.0f / hr;
      float pulse = expf(-powf((ph - 0.15f) * per / 0.07f, 2)) + s->dicrotic * expf(-powf((ph - 0.5f) * per / 0.09f, 2));
      float sig = s->contact ? s->ac * pulse : 0;
      float ca = s->cadence / 60.0f, arm = ca / 2;                   /* step impacts, arm swing */
      float mot = s->cadence > 0 ? s->motion_ac * (sinf(6.2832f * arm * t) + 0.6f * sinf(6.2832f * ca * t + 1)) : 0;
      if (s->dc_steps > 0 && frand() < s->dc_steps / 60.0f / fs) { dc += (frand() < 0.5f ? -1 : 1) * 15000; hrs_alg_dc_changed(&a); }
      float raw = dc - sig + mot + s->noise * gauss() + 0.3f * s->ac * sinf(6.2832f * 0.25f * t + wander) + s->settle * expf(-t / 2.5f);
      int16_t acc[3] = {0, 0, 0};
      if (s->cadence > 0) {
        acc[0] = (int16_t)(350 * sinf(6.2832f * arm * t) + 30 * gauss());
        acc[1] = (int16_t)(200 * sinf(6.2832f * ca * t + 1) + 30 * gauss());
        acc[2] = (int16_t)(-1000 + 120 * sinf(6.2832f * ca * t) + 30 * gauss());
      } else {
        for (int k = 0; k < 3; k++) acc[k] = (int16_t)(5 * gauss());
        acc[2] -= 1000;
      }
      int32_t v = (int32_t)raw;
      if (s->drop > 0 && frand() < s->drop) continue;               /* lost: neither sees it */
      if (s->invalid > 0 && frand() < s->invalid) v = 0;
      uint8_t ob, oc;
      if (old_push(&o, v ? v : (o.count ? (int32_t)o.ring[(o.head + HRS3603_WINDOW - 1) % HRS3603_WINDOW] : (int32_t)raw), &ob, &oc)) { lastb_o = ob; lastc_o = oc; }
      HrsAlgOut out;
      if (hrs_alg_push(&a, v, acc, &out)) {
        lastb_n = out.bpm; lastc_n = out.confidence;
        if (!shown && out.bpm) {
          shown = 1; first_t += t / seeds;
          if (fabsf(out.bpm - hr) >= first_err) { first_err = fabsf(out.bpm - hr); first_bpm = out.bpm; }
        }
      }
      if (t >= next_report) {
        double ref = hr_at(s, t, dur);
        metric_add(&mo, t, lastb_o, lastc_o, ref, 1);
        metric_add(&mn, t, lastb_n, lastc_n, ref, 1);
        if (!s->contact) { if (lastb_o && lastc_o >= 50) contact_conf_old++; if (lastb_n && lastc_n >= 50) contact_conf_new++; }
        next_report += 1.0;
      }
    }
  }
  if (!s->contact) {
    const int pn = 100 * contact_conf_new / MAX(1, mn.seconds);
    printf("%-26s  conf>=50 with no pulse: old %3d%%  new %3d%%  (lower is right)%s\n", s->name,
           100 * contact_conf_old / MAX(1, mo.seconds), pn, pn > s->gate ? "  FAIL" : "");
    return pn > s->gate;
  }
  const double mae_new = mn.n ? mn.abs_err / mn.n : 999;
  printf("%-26s  MAE old %5.1f new %5.1f | <=5bpm old %3d%% new %3d%% | wrong@conf>=70 old %3d%% new %3d%% | 1st within 5 old %4.1fs new %4.1fs\n",
         s->name, mo.n ? mo.abs_err / mo.n : -1, mn.n ? mn.abs_err / mn.n : -1,
         mo.n ? 100 * mo.within5 / mo.n : 0, mn.n ? 100 * mn.within5 / mn.n : 0,
         mo.outputs ? 100 * mo.wrong_conf / mo.outputs : 0, mn.outputs ? 100 * mn.wrong_conf / mn.outputs : 0,
         mo.acq_n ? mo.acq / mo.acq_n : -1, mn.acq_n ? mn.acq / mn.acq_n : -1);
  if (s->settle != 0) printf("  first rate shown after %.1f s, worst %.0f (off by %.0f)%s\n", first_t, first_bpm, first_err, s->first_gate > 0 && first_err > s->first_gate ? "  FAIL" : "");
  if (s->first_gate > 0 && first_err > s->first_gate) return 1;
  if (mae_new > s->gate) printf("  FAIL: new MAE %.1f > %.1f\n", mae_new, s->gate);
  return mae_new > s->gate;
}

/* Replay: t_s,ppg[,ax,ay,az[,ref]] */
static int replay(const char *path) {
  FILE *f = fopen(path, "r");
  if (!f) { perror(path); return 1; }
  static double t[200000]; static int32_t p[200000]; static int16_t ac[200000][3]; static float ref[200000];
  int n = 0, has_acc = 0, has_ref = 0;
  char line[256];
  while (fgets(line, sizeof line, f) && n < 200000) {
    double ts, ax, ay, az, r; long v;
    int k = sscanf(line, "%lf,%ld,%lf,%lf,%lf,%lf", &ts, &v, &ax, &ay, &az, &r);
    if (k < 2) continue;
    t[n] = ts; p[n] = (int32_t)v;
    if (k >= 5) { ac[n][0] = (int16_t)ax; ac[n][1] = (int16_t)ay; ac[n][2] = (int16_t)az; has_acc = 1; }
    ref[n] = (k >= 6) ? (float)r : 0; if (k >= 6) has_ref = 1;
    n++;
  }
  fclose(f);
  if (n < 100) { fprintf(stderr, "too few samples\n"); return 1; }
  double fs = (n - 1) / (t[n - 1] - t[0]);
  int gaps = 0;
  for (int i = 1; i < n; i++) if (t[i] - t[i - 1] > 1.5 / fs) gaps++;
  printf("%d samples over %.1f s: measured %.3f Hz, %d gaps > 1.5 periods\n", n, t[n - 1] - t[0], fs, gaps);
  static HrsAlg a; hrs_alg_init(&a, (float)fs);
  Old o = {.fs = (float)fs};
  double sum_o = 0, sum_n = 0; int cnt_o = 0, cnt_n = 0;
  printf("t_s,old_bpm,old_conf,new_bpm,new_conf,new_raw,motion_mg,ref\n");
  int ob = 0, oc = 0;
  for (int i = 0; i < n; i++) {
    uint8_t b, c; if (old_push(&o, p[i], &b, &c)) { ob = b; oc = c; }
    HrsAlgOut out;
    if (hrs_alg_push(&a, p[i], has_acc ? ac[i] : NULL, &out)) {
      printf("%.1f,%d,%d,%d,%d,%.1f,%.0f,%.0f\n", t[i] - t[0], ob, oc, out.bpm, out.confidence, out.bpm_raw, out.motion_mg, ref[i]);
      if (has_ref && ref[i] > 0 && t[i] - t[0] >= 15) {
        if (ob) { sum_o += fabs(ob - ref[i]); cnt_o++; }
        if (out.bpm) { sum_n += fabs(out.bpm - ref[i]); cnt_n++; }
      }
    }
  }
  if (has_ref) printf("MAE vs reference (after 15 s): old %.2f (%d) new %.2f (%d)\n", cnt_o ? sum_o / cnt_o : -1, cnt_o, cnt_n ? sum_n / cnt_n : -1, cnt_n);
  return 0;
}

int main(int argc, char **argv) {
  if (argc > 1) return replay(argv[1]);
  const float fs = getenv("FS") ? (float)atof(getenv("FS")) : 16.0f, dur = 120.0f;
  const int seeds = 6;
  const Scenario sc[] = {
    {"rest 60", 60, 60, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 1},
    {"rest 75", 75, 75, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 1},
    {"rest 100", 100, 100, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 1},
    {"rest 150", 150, 150, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 1},
    {"rest 48 (bradycardia)", 48, 48, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 1},
    {"strong dicrotic 70", 70, 70, 0.9f, 3000, 150, 0, 0, 0, 0, 0, 1, 1},
    {"strong dicrotic 110", 110, 110, 0.9f, 3000, 150, 0, 0, 0, 0, 0, 1, 1},
    {"low SNR 72", 72, 72, 0.3f, 600, 500, 0, 0, 0, 0, 0, 1, 12},
    {"ramp 70-140-70", 70, -140, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 7},
    {"walking hr100 cad110", 100, 100, 0.3f, 3000, 200, 110, 2500, 0, 0, 0, 1, 3},
    {"walking hr90 cad120", 90, 90, 0.3f, 3000, 200, 120, 2500, 0, 0, 0, 1, 3},
    {"jogging hr140 cad160", 140, 140, 0.3f, 3000, 250, 160, 4000, 0, 0, 0, 1, 3},
    {"jogging hr150=cad150", 150, 150, 0.3f, 3000, 250, 150, 3000, 0, 0, 0, 1, 8},
    {"10% samples lost", 75, 75, 0.3f, 3000, 150, 0, 0, 0.10f, 0, 0, 1, 12},
    {"5% invalid samples", 75, 75, 0.3f, 3000, 150, 0, 0, 0, 0.05f, 0, 1, 1},
    {"DC steps 6/min", 75, 75, 0.3f, 3000, 150, 0, 0, 0, 0, 6, 1, 1},
    {"settling 9000, hr 65", 65, 65, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 3, 9000, 8},
    {"settling -9000, hr 65", 65, 65, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 3, -9000, 8},
    {"settling 30000, hr 65", 65, 65, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 3, 30000, 8},
    {"settling 20000, hr 65", 65, 65, 0.3f, 1000, 150, 0, 0, 0, 0, 0, 1, 3, 20000, 8},
    {"settling 9000, hr 80", 80, 80, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 3, 9000, 8},
    {"settling -9000, hr 80", 80, 80, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 3, -9000, 8},
    {"settling 30000, hr 80", 80, 80, 0.3f, 3000, 150, 0, 0, 0, 0, 0, 1, 3, 30000, 8},
    {"settling 20000, hr 80", 80, 80, 0.3f, 1000, 150, 0, 0, 0, 0, 0, 1, 3, 20000, 8},
    {"no contact (noise only)", 75, 75, 0.3f, 3000, 400, 0, 0, 0, 0, 0, 0, 5},
    {"no contact, walking", 75, 75, 0.3f, 3000, 400, 110, 2500, 0, 0, 0, 0, 5},
  };
  printf("fs %.0f Hz, %d seeds x %.0f s; MAE and <=5 counted from 15 s on outputs given\n", fs, seeds, dur);
  int fails = 0;
  for (size_t i = 0; i < sizeof sc / sizeof sc[0]; i++)
    if (!getenv("SCEN") || strstr(sc[i].name, getenv("SCEN"))) fails += run(&sc[i], seeds, fs, dur);
  puts(fails ? "hrs3603 benchmark FAILED" : "hrs3603 benchmark OK");
  return fails != 0;
}
