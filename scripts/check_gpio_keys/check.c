/* Host check of the Kospet Rock two-button layout in drivers/input/gpio_keys_hold.c (check.sh):
 *   power: tap Up, 0.5-1.5 s Select, >= 1.5 s Up held (Hold Up)
 *   back:  tap Down, 0.5-1.5 s Back, 1.5-2.5 s long Down (Hold Down), >= 2.5 s Back held (Hold Back)
 *   both:  Select held (Hold Center) */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
static char log_[512];
void pbl_input_report_key(unsigned code, bool pressed, bool isr);
#include "gpio_keys_src.c"
void pbl_input_report_key(unsigned code, bool pressed, bool isr) {
  char b[16]; (void)isr;
  snprintf(b, sizeof b, "%s%s ", pressed ? "+" : "-", code == 158 ? "B" : code == 103 ? "U" : code == 108 ? "D" : "S");
  strcat(log_, b);
}
static struct pbl_input_gpio_keys_key keys[2] = {
  {"power", {0}, 103, 40, true, 353, 103, 0},    /* Up / Select / long Up */
  {"back", {0}, 108, 40, false, 158, 108, 158},  /* Down / Back / long Down / longer Back */
};
static struct pbl_input_gpio_keys_key_state st[2];
/* a debounced level change, as gpio_keys.c reports it */
static void set(int k, int lvl) { st[k].pressed = lvl; pbl_input_gpio_keys_hold_report(&st[k]); }
/* next hold step of key k: 0.5 s, then 1.5 s, then 2.5 s */
static void step(int k) { if (st[k].hold_timer.running) { st[k].hold_timer.running = false; prv_held(&st[k].hold_timer); } }
static void synth(int k) { if (st[k].synth_timer.running) { st[k].synth_timer.running = false; prv_synth_release(&st[k].synth_timer); } }
static int ok = 1;
static void expect(const char *what, const char *want) {
  if (strcmp(log_, want) != 0) { printf("FAIL %s: want [%s] got [%s]\n", what, want, log_); ok = 0; }
  log_[0] = 0;
}
int main(void) {
  for (int i = 0; i < 2; i++) {
    st[i].key = &keys[i];
    pbl_input_gpio_keys_hold_init(&st[i]);
  }
  set(0, 1); set(0, 0); expect("tap power = Tap Up", "+U -U ");
  set(1, 1); set(1, 0); expect("tap back = Tap Down", "+D -D ");
  set(0, 1); step(0); expect("power 0.5 s: nothing yet", "");
  set(0, 0); expect("power 0.5-1.5 s = Select (app menu)", "+S -S ");
  set(1, 1); step(1); set(1, 0); expect("back 0.5-1.5 s = Back", "+B -B ");
  set(0, 1); step(0); step(0); expect("power 1.5 s = Up held (Hold Up)", "+U ");
  set(0, 0); expect("...until released", "-U ");
  set(1, 1); step(1); step(1); expect("back 1.5 s: undecided", "");
  set(1, 0); expect("back released 1.5-2.5 s = long Down press (Hold Down)", "+D ");
  synth(1); expect("...released after the long-click time", "-D ");
  set(1, 1); step(1); step(1); step(1); expect("back 2.5 s = Back held (Hold Back)", "+B ");
  set(1, 0); expect("...until released", "-B ");
  set(0, 1); set(1, 1); step(0); step(1); expect("both = Select held (Hold Center)", "+S ");
  set(0, 0); expect("one released: still held", "");
  set(1, 0); expect("both released", "-S ");
  set(0, 1); step(0); set(1, 1); expect("power medium, back joins: Hold Center", "+S ");
  set(1, 0); set(0, 0); expect("both up", "-S ");
  set(0, 1); step(0); step(0); expect("power long-held", "+U ");
  set(1, 1); expect("back joins: Up up, Select held", "-U +S ");
  set(0, 0); set(1, 0); expect("both up", "-S ");
  set(1, 1); step(1); step(1); set(0, 1); expect("back undecided, power joins: Hold Center", "+S ");
  set(0, 0); set(1, 0); expect("both up, no stray Down", "-S ");
  set(1, 1); set(1, 0); expect("back alone works again", "+D -D ");
  puts(ok ? "gpio_keys layout OK" : "gpio_keys layout FAILED");
  return !ok;
}
