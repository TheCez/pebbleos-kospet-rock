/* Host check of the stock-style "look at the watch" wake in drivers/sensor/accel/sc7a20.c (check.sh). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define PBL_ABS(x) ((x) < 0 ? -(x) : (x))
#define TWIST_THRESH_DEFAULT 800
typedef struct { int16_t x, y, z; } WatchSample;
enum { PBL_SENSOR_EVENT_SHAKE, PBL_SENSOR_MOD_X };
struct pbl_sc7a20_state { bool shake; int16_t twist_thresh, look_base; };
struct pbl_sc7a20 { struct pbl_sc7a20_state *state; };
static int wakes;
static void prv_report_event(const struct pbl_sc7a20 *d, int type, int mod, int dir) { (void)d; (void)type; (void)mod; (void)dir; wakes++; }
#include "look.inc"
static struct pbl_sc7a20_state st = {true, 800, 0};
static struct pbl_sc7a20 dev = {&st};
static void pose(int x, int y, int z, int n) { for (int i = 0; i < n; i++) { WatchSample s = {x, y, z}; prv_look(&dev, &s); } }
static int ok = 1;
static void expect(const char *what, int want) { if (wakes != want) { printf("FAIL %s: %d wakes, want %d\n", what, wakes, want); ok = 0; } wakes = 0; }
int main(void) {
  pose(0, 200, -980, 25); expect("arm down / flat-ish, tilted away", 0);
  for (int y = 200; y >= -600; y -= 40) pose(30, y, -800, 1);  /* slow raise towards the face */
  expect("slow raise to reading pose", 1);
  pose(30, -600, -800, 75); expect("holding the reading pose: no repeat", 0);
  pose(0, 50, -990, 10); for (int y = 50; y >= -650; y -= 100) pose(0, y, -760, 1);
  expect("lowered, raised again", 1);
  pose(0, 0, -1000, 50); pose(0, -300, -950, 50); expect("lying flat, small tilt (0.3 g)", 0);
  pose(0, 100, -990, 5); pose(500, -600, -600, 25); expect("turned sideways (|x| 0.5 g)", 0);
  pose(0, 100, 990, 5); pose(0, -600, 800, 25); expect("face down", 0);
  st.shake = false; pose(0, 100, -990, 5); pose(0, -600, -800, 25); expect("motion wake off", 0);
  st.shake = true; st.twist_thresh = 600; pose(0, 100, -990, 5); pose(0, -400, -900, 10);
  expect("high sensitivity: 0.4 g tilt wakes", 1);
  puts(ok ? "look wake OK" : "look wake FAILED");
  return !ok;
}
