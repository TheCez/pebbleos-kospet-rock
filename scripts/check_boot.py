#!/usr/bin/env python3
"""Start-up checks of a built firmware, each from a fault that hung or blanked a real watch.
 1. Device table: the devices of boot/device_order.txt are all there, in that order.
 2. Every device on a bus names the bus as its parent (or it starts first and is "not present": blank screen).
 3. Settings: what rock.conf and the board's defconfig ask for is what the build has. Kconfig drops unknown or
    renamed options silently.
Usage: check_boot.py <build folder> <PebbleOS tree>   (--write: store the current device order)"""
import os, re, subprocess, sys
b, tree = sys.argv[1:3]; root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); elf = b + "/pebbleos.elf"
run = lambda *a: subprocess.run(a, capture_output=True, text=True).stdout
bad = []
table = re.findall(r" r dt_(\w+?)(?:_inst)?_device_entry$", run("arm-pebbleos-eabi-nm", "-n", elf), re.M)
stored = root + "/boot/device_order.txt"
if "--write" in sys.argv: open(stored, "w").write("\n".join(table) + "\n")
want = open(stored).read().split()
if [d for d in table if d in want] != want: bad.append(f"device order changed\n  was {' '.join(want)}\n  now {' '.join(table)}")
extra = [d for d in table if d not in want]
if extra: print("New devices (fine, but look):", *extra)
buses = {"display": "spi3", "touchscreen": "i2c1", "sc7a20": "i2c1", "ppg": "i2c1", "flash0": "qspi"}
cmds = [x for d, bus in buses.items() for x in ("-ex", f'printf "{d} %d\\n", (unsigned)((struct pbl_device *)&dt_{d})->parent == (unsigned)&dt_{bus}')]
parents = run("arm-pebbleos-eabi-gdb", "-batch", "-nx", *cmds, elf).split("\n")
for d in buses:
    if f"{d} 1" not in parents: bad.append(f"{d} does not name {buses[d]} as its parent")
def options(path):
    for line in open(path):
        if m := re.match(r"(CONFIG_\w+)=(.*)|# (CONFIG_\w+) is not set", line.strip()): yield (m[1] or m[3], m[2] if m[1] else "n")
config = dict(options(b + "/.config"))
for path in ("boards/rock/defconfig", "pebble/apps/normal/boards/rock.conf"):
    for name, value in options(f"{tree}/{path}"):
        if name.startswith("CONFIG_PLATFORM_"): continue  # chosen by the release script
        if config.get(name, "n") != value: bad.append(f"{path}: {name}={value}, but the build has {config.get(name, 'no such option')}")
for name in ("CONFIG_WATCHDOG", "CONFIG_CLK_NRF52_LFCLK_RC", "CONFIG_NIMBLE_ID_ADDR_NRF5X_SECOND"):
    if config.get(name) != "y": bad.append(f"{name} must be on")
if bad: sys.exit("BOOT_BAD: " + "\n".join(bad))
print(f"BOOT_OK {len(table)} devices in order, parents and settings right")
