# Rock watch port

Changes that let [PebbleOS](https://github.com/coredevices/PebbleOS) run on the Kospet Rock (nRF52840). Only the changes: no PebbleOS
source, no fonts, no installable firmware.

> Unofficial. Not made, endorsed or supported by Core Devices, Kospet or Espruino. Pebble and PebbleOS are trademarks of Core Devices LLC;
> the names only say what this works with. Please don't ask them for support. Flashing can make a watch unusable: at your own risk.

Works on the watch: colour display (Pebble Time apps, 144x168, scaled), touch, buttons, vibration, raise to wake, heart rate, battery estimate,
updates and switching from the phone with Rock Updater. Used with Android; iPhone notifications are untested. Heart rate is for hobby use, not medical.

- `apply.sh` gets PebbleOS at the right revision and applies `patches/`
- `scripts/rock_release_all.sh pt_crisp` builds it, checks it and makes the update file; the other `check_*` are tests on the computer
- `asset_installer/` the small program that stores the system's pictures and fonts on the watch

The scripts expect, in this folder: PebbleOS's SDK 0.1.21 in `.sdk-0.1.21` (and an Arm GCC in `.sdk`), a Python environment with PebbleOS's
requirements in `.venv`, host tools in `build/sysroot` (or on `PATH`), and `keys/espruino_dfu_private_key.pem`: the key Espruino publishes as
`targets/nrf5x_dfu/dfu_private_key.pem`, the only one the Rock's bootloader accepts. Rock Updater next to this folder, as
`kospet_rock_updater`, and this folder named `kospet_rock_pebble_os`. Comments name some notes (`reports/...`) that aren't published.

**Don't share what you build.** PebbleOS's resources include fonts whose licence isn't clear to us.

The heart rate driver, raise to wake and the battery curve were written after studying how the watch's original firmware behaves, to make the
sensor work with other software. No original firmware is included here.

## Licence

Apache License 2.0 (`LICENSE`), as PebbleOS. Except: `drivers/sensor/accel/sc7a20_twist.h`, from Espruino, MPL-2.0 (`LICENSES/MPL-2.0.txt`);
the display's init sequence, from jeffmer's WatchApps, MIT (`LICENSES/MIT-WatchApps.txt`); `boards/rock/rock.dts`, GPL-2.0-only or BSD-2-Clause,
as PebbleOS's other boards.
