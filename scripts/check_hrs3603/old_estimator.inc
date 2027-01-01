/* Frozen copy of the pre-2026-11-25 estimator (drivers/hrm/hrs3603.c hrs3603_bpm, a port of the
 * Espruino C16HRM.js autocorrelation): the baseline the new estimator is benchmarked against. */
#define HRS3603_WINDOW 128U
#define MIN_PERIODICITY 20U
static uint8_t old_bpm(const float *b, uint16_t n, float rate_hz, uint8_t *confidence) {
  static float x[HRS3603_WINDOW];
  float mean = 0.0f;
  *confidence = 0U;
  if (n < 16U || n > HRS3603_WINDOW) {
    return 0U;
  }
  const uint16_t m = n - 4U;

  for (uint16_t i = 0U; i < m; i++) { /* derivative filter */
    x[i] = (b[i] + b[i + 1U] - b[i + 3U] - b[i + 4U]) / 3.0f;
    mean += x[i];
  }
  mean /= (float)m;
  for (uint16_t i = 0U; i < m; i++) {
    x[i] -= mean;
  }

  /* autocorrelation over the lags of 200..40 bpm */
  const int lo = MAX(3, (int)(60.0f * rate_hz / 200.0f));
  const int hi = MIN((int)(m >> 1), (int)(60.0f * rate_hz / 40.0f + 0.999f));
  float r[HRS3603_WINDOW / 2U + 2U] = {0};
  float r0 = 0.0f, max = 0.0f;

  for (uint16_t i = 0U; i < m; i++) {
    r0 += x[i] * x[i];
  }
  r0 /= (float)m;
  for (int lag = lo - 1; lag <= hi + 1; lag++) {
    float s = 0.0f;
    for (int i = 0; i + lag < m; i++) {
      s += x[i] * x[i + lag];
    }
    r[lag] = s / (float)(m - lag);
  }
  for (int lag = lo; lag <= hi; lag++) {
    max = MAX(max, r[lag]);
  }
  if (max <= 0.0f) {
    return 0U;
  }
  /* first local peak >= 50 % of the maximum: the period, not a multiple of it */
  for (int lag = lo; lag <= hi; lag++) {
    if (r[lag] >= 0.5f * max && r[lag] >= r[lag - 1] && r[lag] >= r[lag + 1]) {
      /* parabolic peak: sub-sample period (25 Hz alone steps 115/125 bpm around 120) */
      const float den = r[lag - 1] - 2.0f * r[lag] + r[lag + 1];
      const float frac = (den < 0.0f) ? CLIP(0.5f * (r[lag - 1] - r[lag + 1]) / den, -0.5f, 0.5f) : 0.0f;
      const int bpm = (int)(60.0f * rate_hz / ((float)lag + frac) + 0.5f);
      if (bpm < 40 || bpm > 200) {
        continue;
      }
      if (r0 > 0.0f) {
        *confidence = (uint8_t)CLIP((int)(100.0f * r[lag] / r0 + 0.5f), 0, 100);
      }
      /* ponytail: fixed floor against noise (no pulse gave ~10); tune with real wrist data */
      return (*confidence >= MIN_PERIODICITY) ? (uint8_t)bpm : 0U;
    }
  }
  return 0U;
}
