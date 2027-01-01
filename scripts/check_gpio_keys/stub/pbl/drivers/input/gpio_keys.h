#include <stdbool.h>
#include <stdint.h>
struct pbl_timer { void (*fn)(struct pbl_timer *); bool running; };
struct pbl_gpio { int level; };
#define PBL_MSEC(x) (x)
static inline void pbl_timer_init(struct pbl_timer *t, void (*f)(struct pbl_timer *)) { t->fn = f; t->running = false; }
static inline void pbl_timer_start(struct pbl_timer *t, uint32_t ms) { (void)ms; t->running = true; }
static inline void pbl_timer_stop(struct pbl_timer *t) { t->running = false; }
struct pbl_input_gpio_keys_key { const char *label; struct pbl_gpio gpio; uint16_t code; uint16_t debounce_interval_ms; bool wakeup_source; uint16_t hold_code; uint16_t long_code; uint16_t longer_code; };
#define PBL_INPUT_GPIO_KEYS_HOLD_MS 500U
#define PBL_INPUT_GPIO_KEYS_LONG_HOLD_MS 1500U
#define PBL_INPUT_GPIO_KEYS_LONGER_HOLD_MS 2500U
#define PBL_INPUT_GPIO_KEYS_SYNTH_LONG_MS 600U
struct pbl_input_gpio_keys_key_state { const struct pbl_input_gpio_keys_key *key; struct pbl_timer timer; bool pressed; struct pbl_timer hold_timer; struct pbl_timer synth_timer; uint8_t phase; uint16_t synth_code; };
void pbl_input_gpio_keys_hold_init(struct pbl_input_gpio_keys_key_state *state);
void pbl_input_gpio_keys_hold_report(struct pbl_input_gpio_keys_key_state *state);
