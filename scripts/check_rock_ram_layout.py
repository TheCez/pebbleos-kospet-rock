#!/usr/bin/env python3
"""Refuse a Rock build whose app/worker RAM layout would assert at boot.

- ARMv7-M MPU (kernel/arch/arm/mpu_armv7m.c): each region must start and end on a subregion
  boundary (block/8) of a power-of-two block. The colour build v1 violated this and reset at boot.
- System apps get the largest segment (app_manager.c) plus their runtime, which must fit the region.
Usage: check_rock_ram_layout.py <build dir> <nm>
"""
import re, subprocess, sys

b, nm = sys.argv[1], sys.argv[2]
sym = {}
for line in subprocess.run([nm, f"{b}/pebbleos.elf"], capture_output=True, text=True).stdout.split("\n"):
    p = line.split()
    if len(p) == 3:
        sym[p[2]] = int(p[0], 16)
cfg = dict(re.findall(r"^(CONFIG_\w+)=(\d+)$", open(f"{b}/.config").read(), re.M))

def mpu_ok(base, size):
    blk = 32
    while blk < size:
        blk <<= 1
    while blk <= 4 << 20:
        sub, s = blk // 8, base & (blk - 1)
        if s % sub == 0 and (s + size) % sub == 0 and s + size <= blk:
            return True
        blk <<= 1
    return False

errors = []
for name in ("APP", "WORKER"):
    base, size = sym[f"__{name}_RAM__"], sym[f"__{name}_RAM_size__"]
    if not mpu_ok(base, size):
        errors.append(f"{name} RAM 0x{base:x}+0x{size:x} breaks the ARMv7-M MPU subregion rule")
seg = max(int(cfg.get(f"CONFIG_APP_RAM_{k}_SEGMENT_SIZE", 0)) for k in ("2X", "3X", "4X"))
rt = max(int(cfg.get(f"CONFIG_APP_RAM_{k}_RUNTIME_SIZE", 0)) for k in ("2X", "3X", "4X"))
if seg + rt > sym["__APP_RAM_size__"]:
    errors.append(f"system apps need {seg}+{rt} > app RAM {sym['__APP_RAM_size__']}")
import os
# Internal flash: Espruino's FDS (bonds) at 0xF5000-0xF7FFF, the diag log page at 0xF4000.
end = 0x26000 + os.path.getsize(f"{b}/pebbleos.bin")
cfgtxt = open(f"{b}/.config").read()
limit = 0xF4000 if "CONFIG_BOARD_ROCK_DIAG=y" in cfgtxt and "CONFIG_PLATFORM_COLOR=y" not in cfgtxt else 0xF5000
if end > limit:
    errors.append(f"image ends 0x{end:x}, past 0x{limit:x} (diag page / Espruino FDS)")
heap = sym["_heap_end"] - sym["_heap_start"]
print(f"RAM_LAYOUT app=0x{sym['__APP_RAM__']:x}+{sym['__APP_RAM_size__']} seg={seg} runtime={rt} "
      f"kernel_heap={heap} image_end=0x{end:x}")
if errors:
    sys.exit("RAM_LAYOUT_BAD: " + "; ".join(errors))
