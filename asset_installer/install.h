/* Copies the asset pack into the external SPI NOR, page by page. Pages that already match are left
 * alone, so a repeated or interrupted run continues where it was. Writes only [BANK, BANK + BANK_SIZE).
 * The includer provides nor_xfer(), tick_ms() (also feeds the watchdog) and progress(). */
#include <stdint.h>

#define BANK      0x200000u   /* system-resources-bank-0 in boards/rock/rock.dts */
#define BANK_SIZE 0xC0000u    /* behind it: both firmwares, kospet_rock_updater/switcher/switch.h */
#define SECTOR    4096u
#define PROG      256u

enum { INSTALL_OK, INSTALL_BAD_SIZE, INSTALL_NO_CHIP, INSTALL_BUSY, INSTALL_VERIFY };

static void nor_xfer(const uint8_t *tx, int ntx, uint8_t *rx, int nrx); /* ntx + nrx <= 4 + PROG */
static uint32_t tick_ms(void);
static void progress(uint32_t done, uint32_t total);

static void nor_cmd(uint8_t c) { nor_xfer(&c, 1, 0, 0); }

static int nor_idle(uint32_t limit_ms) {
  const uint32_t t = tick_ms();
  for (;;) {
    uint8_t c = 0x05, s = 0xFF;
    nor_xfer(&c, 1, &s, 1);
    if (!(s & 1)) return 1;
    if (tick_ms() - t > limit_ms) return 0;
  }
}

static int nor_wake(void) {
  nor_cmd(0xAB);                                 /* release from deep power-down */
  for (uint32_t t = tick_ms(); tick_ms() - t < 3;) {}
  if (!nor_idle(5000)) return 0;                 /* an erase the last firmware left running */
  nor_cmd(0x66); nor_cmd(0x99);                  /* software reset, as PebbleOS does */
  for (uint32_t t = tick_ms(); tick_ms() - t < 3;) {}
  uint8_t c = 0x9F, id[3] = {0};
  nor_xfer(&c, 1, id, 3);
  return !((id[0] == 0x00 || id[0] == 0xFF) && id[0] == id[1] && id[1] == id[2]);
}

/* Byte @p i of the pack, 0xFF (erased) after its end */
static uint8_t pack_at(const uint8_t *pack, uint32_t size, uint32_t i) { return i < size ? pack[i] : 0xFF; }

static int page_matches(const uint8_t *pack, uint32_t size, uint32_t off) {
  uint8_t b[PROG];
  for (uint32_t o = off; o < off + SECTOR; o += PROG) {
    const uint32_t a = BANK + o;
    const uint8_t c[4] = {0x03, (uint8_t)(a >> 16), (uint8_t)(a >> 8), (uint8_t)a};
    nor_xfer(c, 4, b, PROG);
    for (uint32_t i = 0; i < PROG; i++) if (b[i] != pack_at(pack, size, o + i)) return 0;
  }
  return 1;
}

static int page_write(const uint8_t *pack, uint32_t size, uint32_t off) {
  uint32_t a = BANK + off;
  const uint8_t e[4] = {0x20, (uint8_t)(a >> 16), (uint8_t)(a >> 8), (uint8_t)a};
  nor_cmd(0x06);
  nor_xfer(e, 4, 0, 0);
  if (!nor_idle(3000)) return 0;
  for (uint32_t o = off; o < off + SECTOR && o < size; o += PROG) {
    uint8_t w[4 + PROG];
    a = BANK + o;
    w[0] = 0x02; w[1] = (uint8_t)(a >> 16); w[2] = (uint8_t)(a >> 8); w[3] = (uint8_t)a;
    for (uint32_t i = 0; i < PROG; i++) w[4 + i] = pack_at(pack, size, o + i);
    nor_cmd(0x06);
    nor_xfer(w, sizeof w, 0, 0);
    if (!nor_idle(100)) return 0;
  }
  return 1;
}

static int install(const uint8_t *pack, uint32_t size) {
  if (size == 0 || size > BANK_SIZE) return INSTALL_BAD_SIZE;
  if (!nor_wake()) return INSTALL_NO_CHIP;
  for (uint32_t off = 0; off < size; off += SECTOR) {
    int tries = 0;
    while (!page_matches(pack, size, off)) {
      if (tries++ == 3) return INSTALL_VERIFY;
      if (!page_write(pack, size, off)) return INSTALL_BUSY;
    }
    progress(off + SECTOR < size ? off + SECTOR : size, size);
  }
  for (uint32_t off = 0; off < size; off += SECTOR)   /* everything once more, after the last write */
    if (!page_matches(pack, size, off)) return INSTALL_VERIFY;
  return INSTALL_OK;
}
