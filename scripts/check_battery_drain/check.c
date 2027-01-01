/* Host check of pebble/apps/common/services/battery/voltage/battery_drain.c (run check.sh). */
#include <assert.h>
#include <stdio.h>
#include <pebble/services/battery/battery_drain.h>

int main(void) {
  BatteryDrain d;
  battery_drain_init(&d);
  /* no rate yet: fallback, 72 h per 100 %, reserve 5 % */
  assert(battery_drain_hours(&d, 95, 5, 72) == 64);
  /* discharge at 2 %/h, sampled every minute for 6 h from 100 % */
  for (unsigned m = 0; m <= 360; m++) battery_drain_sample(&d, 1000 + m * 60, (uint8_t)(100 - (2 * m) / 60), false);
  printf("rate %.2f %%/h\n", d.rate);
  assert(d.rate > 1.8f && d.rate < 2.2f);
  assert(battery_drain_hours(&d, 88, 5, 72) >= 39 && battery_drain_hours(&d, 88, 5, 72) <= 46);
  /* usage triples (6 %/h): within the 12 h window the rate follows */
  uint32_t t = 1000 + 360 * 60; uint8_t p = 88;
  for (unsigned m = 1; m <= 12 * 60; m++) { if (m % 10 == 0 && p > 6) p--; battery_drain_sample(&d, t + m * 60, p, false); }
  printf("rate after heavier use %.2f %%/h\n", d.rate);
  assert(d.rate > 5.0f && d.rate < 7.0f);
  /* charging: rate kept as the previous discharge's, current cleared */
  battery_drain_sample(&d, t + 13 * 3600, 50, true);
  assert(d.rate == 0.0f && d.prev_rate > 5.0f);
  assert(battery_drain_hours(&d, 65, 5, 72) >= 8 && battery_drain_hours(&d, 65, 5, 72) <= 12);
  assert(battery_drain_hours(&d, 5, 5, 72) == 0);
  puts("battery_drain OK");
  return 0;
}
