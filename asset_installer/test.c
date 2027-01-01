/* Host test: install() against a simulated SPI NOR (programming only clears bits, erase needs WREN,
 * page wrap, busy time, deep power-down) with interruptions, failing writes and a dead chip. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "install.h"

#define CHIP 0x800000u
static uint8_t chip[CHIP], before[CHIP];
static uint32_t ms, busy_until, erases, programs, calls;
static int wel, asleep, dead, stuck, bad_programs, die_after;

static uint32_t tick_ms(void) { return ms++; }
static void progress(uint32_t d, uint32_t t) { assert(d <= t); }
static void nor_xfer(const uint8_t *tx, int ntx, uint8_t *rx, int nrx) {
  assert(ntx + nrx <= 4 + (int)PROG);
  calls++;
  if (dead) { if (nrx) memset(rx, 0xFF, nrx); return; }
  if (tx[0] == 0xAB) { asleep = 0; return; }
  assert(!asleep);
  const int busy = stuck || ms < busy_until;
  const uint32_t a = ntx >= 4 ? (uint32_t)tx[1] << 16 | tx[2] << 8 | tx[3] : 0;
  switch (tx[0]) {
    case 0x05: rx[0] = busy | wel << 1; break;
    case 0x06: assert(!busy); wel = 1; break;
    case 0x66: case 0x99: assert(!busy); break;
    case 0x9F: rx[0] = 0x0B; rx[1] = 0x40; rx[2] = 0x17; break;
    case 0x03: assert(!busy); memcpy(rx, chip + a, nrx); break;
    case 0x20:
      assert(!busy && wel && a % SECTOR == 0 && a >= BANK && a + SECTOR <= BANK + BANK_SIZE);
      memset(chip + a, 0xFF, SECTOR); wel = 0; busy_until = ms + 60; erases++;
      if (die_after && (int)erases == die_after) { a % 2 ? 0 : memset(chip + a, 0xA5, SECTOR / 2); dead = 1; }
      break;
    case 0x02:
      assert(!busy && wel && a >= BANK && a + ntx - 4 <= BANK + BANK_SIZE && a % PROG == 0);
      for (int i = 4; i < ntx; i++) chip[(a & ~255u) | ((a + i - 4) & 255u)] &= tx[i];
      if (bad_programs) { bad_programs--; chip[a + 7] &= 0x0F; chip[a + 9] = 0; }
      wel = 0; busy_until = ms + 2; programs++; break;
    default: assert(!"unexpected command");
  }
}
static void fresh(void) {
  for (uint32_t i = 0; i < CHIP; i++) chip[i] = (uint8_t)rand();
  memcpy(before, chip, CHIP);
  erases = programs = 0; ms = busy_until = 0; wel = 0; asleep = 1; dead = stuck = bad_programs = die_after = 0;
}
static void check(const uint8_t *p, uint32_t n) {
  const uint32_t end = (n + SECTOR - 1) / SECTOR * SECTOR;
  assert(!memcmp(chip + BANK, p, n));
  for (uint32_t i = n; i < end; i++) assert(chip[BANK + i] == 0xFF);
  assert(!memcmp(chip, before, BANK) && !memcmp(chip + BANK + end, before + BANK + end, CHIP - BANK - end));
}
int main(int argc, char **argv) {
  static uint8_t p[BANK_SIZE + 1];
  uint32_t n = 532385;
  for (uint32_t i = 0; i < sizeof p; i++) p[i] = (uint8_t)rand();
  if (argc > 1) { FILE *f = fopen(argv[1], "rb"); assert(f); n = fread(p, 1, sizeof p, f); fclose(f); }
  const uint32_t pages = (n + SECTOR - 1) / SECTOR;

  fresh(); assert(install(p, n) == INSTALL_OK); check(p, n); assert(erases == pages);
  erases = programs = 0; asleep = 1;                           /* again: nothing is rewritten */
  assert(install(p, n) == INSTALL_OK && !erases && !programs); check(p, n);
  fresh(); die_after = 40; assert(install(p, n) != INSTALL_OK); /* power lost in page 40 */
  dead = die_after = 0; erases = 0; busy_until = ms; wel = 0; asleep = 1;
  assert(install(p, n) == INSTALL_OK && erases == pages - 39); check(p, n);
  fresh(); bad_programs = 2; assert(install(p, n) == INSTALL_OK); check(p, n);
  fresh(); bad_programs = 1 << 30; assert(install(p, n) == INSTALL_VERIFY);
  fresh(); busy_until = 300; assert(install(p, n) == INSTALL_OK); check(p, n);
  fresh(); dead = 1; assert(install(p, n) != INSTALL_OK && !erases);
  fresh(); stuck = 1; assert(install(p, n) == INSTALL_NO_CHIP && !erases);
  fresh(); assert(install(p, 0) == INSTALL_BAD_SIZE && install(p, BANK_SIZE + 1) == INSTALL_BAD_SIZE && !erases);
  fresh(); assert(install(p, BANK_SIZE) == INSTALL_OK); check(p, BANK_SIZE);
  printf("asset_installer OK (%u bytes, %u pages)\n", n, pages);
}
