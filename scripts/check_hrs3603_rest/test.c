/* The HRS3603 driver and its HRM backend against a simulated sensor: how soon the LED goes out off
 * the wrist, how often it looks again, and that it comes back. Time is virtual. */
#include <assert.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- just enough of the kernel ---- */
#define PBL_MIN(a, b) ((a) < (b) ? (a) : (b))
#define PBL_MAX(a, b) ((a) > (b) ? (a) : (b))
#define PBL_ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define PBL_CONTAINER_OF(p, t, m) ((__typeof__(t) *)((const char *)(p) - __builtin_offsetof(struct pbl_hrs3603, m)))
#define PBL_MSEC(x) (x)
#define nullptr NULL
typedef int64_t pbl_tick_t;
struct pbl_work { int x; };
struct pbl_timer { int x; };
struct pbl_sensor { int x; };
struct pbl_i2c_dev { int x; };
struct pbl_gpio { int x; };
struct pbl_irq_spec { void *intc; };
struct pbl_sensor_chan_spec { int x; };
struct pbl_sensor_frame;
struct pbl_sensor_chan { int x; };
struct pbl_sensor_attr_avail { int kind; size_t num; const int32_t *vals; };
struct pbl_sensor_batch { const uint8_t *data; const struct pbl_sensor_chan *chans; uint8_t num_chans;
  uint16_t stride, num_frames; uint64_t timestamp_us; uint32_t interval_us; };
enum pbl_sensor_type { T };
enum pbl_sensor_attr { PBL_SENSOR_ATTR_SAMPLING_FREQUENCY, PBL_SENSOR_ATTR_REPORT_LATENCY, PBL_SENSOR_ATTR_BATCH_MAX,
  PBL_SENSOR_ATTR_ENABLE, PBL_SENSOR_ATTR_TIA_RESISTANCE, PBL_SENSOR_ATTR_LED_CURRENT };
enum { PBL_SENSOR_AVAIL_LIST, PBL_SENSOR_AVAIL_RANGE };
struct pbl_sensor_ops { int (*init)(const struct pbl_sensor *); void *read, *attr_set, *attr_get, *attr_get_avail; };
#define PBL_SENSOR_CHAN(...) {0}
#define PBL_GPIO_INPUT 0
#define PBL_SENSOR_LATENCY_NONE (-1)

static uint32_t now, timer_at, next_irq;
static int pbl_sys_workq;
static bool work_queued, irq_on, led, contact, bus_broken;
static uint8_t regs[256], pool[48];
static void (*timer_fn)(struct pbl_timer *), (*work_fn)(struct pbl_work *), (*irq_fn)(void *);
static uint64_t pbl_uptime_ticks(void) { return (uint64_t)now + 1; }
static uint64_t pbl_uptime_us(void) { return (uint64_t)now * 1000; }
#define pbl_ticks_to_ms(t) (t)
#define pbl_sleep_ms(ms) ((void)0)
#define pbl_timer_init(t, f) (timer_fn = (f))
#define pbl_timer_start(t, ms) (timer_at = now + (ms))
#define pbl_timer_stop(t) (timer_at = 0)
#define pbl_work_init(w, f) (work_fn = (f))
#define pbl_work_submit(q, w) ((void)(q), work_queued = true)
#define pbl_sensor_lock(s) ((void)0)
#define pbl_sensor_unlock(s) ((void)0)
#define pbl_sensor_buf_alloc(s, x) pool
#define pbl_gpio_configure(g, m) 0
#define pbl_intc_request(i, f, a) (irq_fn = (f), 0)
#define pbl_intc_enable(i) (irq_on = true, 0)
#define pbl_intc_disable(i) (irq_on = false, 0)
static void pbl_put_le24(uint32_t v, uint8_t *b) { b[0] = v; b[1] = v >> 8; b[2] = v >> 16; }
static void pbl_sensor_report(const struct pbl_sensor *s, const struct pbl_sensor_batch *b);
static int pbl_i2c_reg_write_byte(const struct pbl_i2c_dev *d, uint8_t r, uint8_t v) {
  if (bus_broken) return -EIO;
  regs[r] = v;
  if (r == 0x1a && v == 0x13) led = false;             /* sleep */
  if (r == 0x01) { if (v == 0x07 && !led) next_irq = now + 1000; led = v == 0x07; }
  return 0;
}
static int pbl_i2c_reg_read_byte(const struct pbl_i2c_dev *d, uint8_t r, uint8_t *v) { *v = r == 0 ? 0x23 : regs[r]; return 0; }
static int pbl_i2c_burst_read(const struct pbl_i2c_dev *d, uint8_t r, uint8_t *b, size_t n) {
  memset(b, 0, n);
  const uint32_t pulse = 20000 + (uint32_t)(400 * sin(now / 1000.0 * 2 * M_PI * 1.2));
  if (r == 0xA6) pbl_put_le24(contact ? 30000 : 900, b);
  else if (r == 0xA0) pbl_put_le24(300000, b);
  else pbl_put_le24(pulse, b);
  return 0;
}
#include <stddef.h>
#include <pbl/util/trig.h>
#include "hrs3603.h.inc"
#include "hrs3603.c.inc"

/* ---- HRM service ---- */
#define CONFIG_HRM_BACKEND_HRS3603
struct hrm_ppg_session { int x; };
struct hrm_ppg_frame { int32_t value[1]; int16_t accel_mg[3]; };
struct hrm_ppg_backend { int (*start)(const struct hrm_ppg_session *); void (*stop)(void); void (*process)(const struct hrm_ppg_frame *); };
static uint32_t off_events, bpm_events, first_off3;
static bool wear;
static void hrm_ppg_report_wear(bool w) { wear = w; }
static void hrm_ppg_report_bpm(uint8_t b, uint8_t c) {
  if (wear) { bpm_events++; off_events = 0; } else if (++off_events == 3) first_off3 = now;
}
#define HRM_PPG_BACKEND backend
#include "hrs3603_alg.c.inc"
static void pbl_sensor_report(const struct pbl_sensor *s, const struct pbl_sensor_batch *b) {
  for (int i = 0; i < b->num_frames; i++) {
    const uint8_t *d = b->data + 3 * i;
    backend.process(&(struct hrm_ppg_frame){.value = {d[0] | d[1] << 8 | d[2] << 16}});
  }
}

static struct pbl_hrs3603_state state = {.latency_us = PBL_SENSOR_LATENCY_NONE};
static struct pbl_hrs3603 dev = {.state = &state, .irq = {.intc = &state}};
static uint32_t lit;
static bool moving;
static void run(uint32_t ms) {
  for (const uint32_t end = now + ms; now < end;) {
    now++; lit += led;
    if (now % 40 == 0 && state.enabled) hrs3603_accel(moving && now % 800 < 400 ? 300 : rand() % 30, rand() % 30, 1000 + rand() % 30); /* 25 Hz, with noise */
    if (led && irq_on && now >= next_irq) { next_irq = now + 1000; irq_fn(NULL); }
    if (timer_at && now >= timer_at) { timer_at = 0; timer_fn(NULL); }
    if (work_queued) { work_queued = false; work_fn(NULL); }
  }
}
static uint32_t until_led(bool want, uint32_t max) { const uint32_t t = now; while (led != want && now - t < max) run(1); return now - t; }
static void set(enum pbl_sensor_attr a, int32_t v) { assert(prv_attr_set(&dev.sensor, (struct pbl_sensor_chan_spec){0}, a, &v) == 0); }
static void start(void) { assert(backend.start(NULL) == 0); off_events = bpm_events = first_off3 = 0; set(PBL_SENSOR_ATTR_SAMPLING_FREQUENCY, 16000); set(PBL_SENSOR_ATTR_REPORT_LATENCY, 0); }
static void stop(void) { set(PBL_SENSOR_ATTR_REPORT_LATENCY, -1); backend.stop(); }

int main(void) {
  setbuf(stdout, NULL);
  assert(pbl_hrs3603_ops.init(&dev.sensor) == 0 && !led);

  /* started off the wrist */
  uint32_t t = now;
  start(); assert(led);
  const uint32_t a = until_led(false, 20000);
  printf("first: LED out %u ms, third report %u ms\n", a, first_off3 - t);
  assert(a <= 5500 && first_off3 && first_off3 - t < a); /* the wear gate hears it before the rest */
  printf("off at start: LED out after %u ms\n", a);
  lit = 0; run(60000);
  printf("lying still: lit %u ms in the next minute, ", lit);
  assert(lit > 1000 && lit < 3500);                       /* one look */
  lit = 0; run(3600000); printf("%u ms in the hour after\n", lit); assert(!lit);
  moving = true; run(60000); lit = 0; run(600000);
  printf("carried around, not worn: lit %u %% of the time\n", lit / 6000); assert(lit > 60000 && lit < 150000);
  moving = false; run(60000); lit = 0; run(60000); assert(!lit);
  /* put on: it finds the wrist as soon as it moves, stays on and measures */
  contact = true; moving = true; t = now; until_led(true, 11000); moving = false; bpm_events = 0;
  printf("put on: LED back after %u ms\n", now - t); assert(now - t < 1000);
  lit = 0; run(60000); assert(lit > 59000 && bpm_events > 10 && wear);
  /* taken off while measuring */
  contact = false; off_events = first_off3 = 0; t = now;
  const uint32_t b = until_led(false, 20000);
  printf("taken off: reported after %u ms, LED out after %u ms\n", first_off3 - t, b);
  assert(b <= 6000 && first_off3 && first_off3 - t <= b);
  /* a short loss of contact doesn't stop it */
  contact = true; run(30000); assert(led);
  contact = false; run(3000); contact = true; lit = 0; run(20000); assert(lit == 20000);
  /* a bus error at a look: tries again later */
  contact = false; until_led(false, 20000); bus_broken = true; run(25000); assert(!led); bus_broken = false;
  contact = moving = true; until_led(true, 11000); moving = false; run(5000); assert(led && state.mode == HRS3603_MODE_FIFO);
  /* stopping while it rests: never lit again */
  contact = false; until_led(false, 20000); stop(); lit = 0; run(60000); assert(!lit && state.mode == HRS3603_MODE_OFF);
  start(); assert(led); stop(); assert(!led);
  puts("check_hrs3603_rest OK");
}
