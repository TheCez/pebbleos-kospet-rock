# PebbleOS for the Kospet Rock

Patches, build scripts and an automatic update system that make [PebbleOS](https://github.com/coredevices/PebbleOS) run on the Kospet Rock
(also named C16, nRF52840), a 240x280 colour touch watch.

> Unofficial. Not made, endorsed or supported by Core Devices, Kospet or Espruino. Pebble and PebbleOS are trademarks of Core Devices LLC; the
> names only say what this works with. Please don't ask them for support. Flashing can make a watch unusable: at your own risk. Heart rate is
> for hobby use, not medical.

**[How to install](https://github.com/TheCez/rock-releases#install)**: in the releases repository, with all downloads.

## What works

Colour display as a Pebble Time (144x168 apps, scaled to fill the screen), touch, two buttons mapped to Pebble's four, vibration, raise and
twist to wake, heart rate, battery level with a time estimate, notifications, calls, music with artwork, weather, apps and watchfaces from the
store, updates from the phone, quick switching with Espruino.

Doesn't: iPhone notifications and music (Android only), microphone and speaker (the watch has none), Workout app (no space).

## What we changed in PebbleOS

Everything is switched by options, so other boards build as before.

| Area | Change | Why |
| --- | --- | --- |
| Start-up | Runs at `0x26000` behind the installed Espruino bootloader; never enables the SoftDevice, never writes UICR | No debug port: the bootloader is the only way in |
| Clock | 32 kHz from the calibrated internal RC; frees a calibration left stuck by the previous system | No crystal |
| Watchdog, recovery | Runs from reset; escape to update mode; the last crash is shown in Settings | No reset button |
| Display | New ST7789 driver: RGB444, 3:2 scaling with thin lines kept crisp, panel sleep | Other screen |
| Touch | CST816S with its stock firmware, wake on double tap | |
| Buttons | Tap and hold codes: two buttons act as four | |
| Motion | New SC7A20 driver: FIFO streaming, raise and twist to wake | |
| Heart rate | New HRS3603 driver and spectral estimator, rests when the watch isn't worn | |
| Battery | The cell's own curve, drain estimate, DC/DC converter, slower idle phone link | |
| Platform | A Basalt (Pebble Time) colour platform with its resource list | 256 KB RAM can't hold a larger one |
| Bluetooth | Own address, apart from Espruino's | Pairing survives switching |
| Music | Artwork on this platform too | |
| Phone updates | Nordic DFU service that restarts into the bootloader, and reports the assets' checksum | For Rock Updater |
| Size | What the Rock has no hardware for is off: voice, analytics, developer endpoints, iPhone clients | The firmware must end below `0xF5000` |

## How it is kept up to date

Only the differences live here. `upstream.env` names the PebbleOS commit they were made for; `apply.sh` fetches that commit and applies them.

```
 twice a month            conflict or failed check?
 newest PebbleOS ──▶ git moves the patches ──▶ Copilot repairs them (AGENTS.md) ──▶ guard ──▶ build + checks ──▶ beta in rock-releases
                                └──────────────── no: no AI used ───────────────────┘   └─ start-up code touched, too large, a check failed:
                                                                                            stop, open an issue, a human decides
```

- **Guard** (`scripts/guard.py`, rules in `boot/guard.txt`): start-up code, board settings and features can't change unseen.
- **Checks** (`scripts/check_all.sh`): PebbleOS's own unit and fuzz tests, about 640 (on GitHub); the port's tests; device order and parents, settings, RAM layout; sizes of firmware, assets and stored
  copy; signature; the installer and switch programs run on an emulated chip.
- Copilot adds a test when a repair changes how our code works. Tests can only be added, never weakened.
- Copilot has no write access and can't release; its patches are checked and built again on a clean machine.
- Nothing new for the Rock upstream: no build, and no update in the app. Versions are PebbleOS's own
  (`4.48.0`) and our maintenance number: `4.48.0.001`. That one starts again with each new PebbleOS version, and only goes up when the firmware changes.
- Two branches: **beta** has the newest patches, **main** those tried on a watch. Automatic updates go onto beta and come out as a beta build.
- After trying it on a watch, run [**Release** in rock-releases](https://github.com/TheCez/rock-releases/actions/workflows/release.yml): it makes that build the latest. Then run
  **Actions → Merge what was released** here, which merges it into main. Own changes go onto beta too.

A check on a computer can't prove that a watch starts. That is why betas exist.

### Automation: set up once

| Secret of this repository | What | 
| --- | --- |
| `COPILOT_TOKEN` | A [fine-grained token](https://github.com/settings/personal-access-tokens/new) of an account with Copilot, with the account permission "Copilot Requests" and nothing else |
| `RELEASES_KEY` | Deploy key with write access to rock-releases |
| `UPDATER_KEY` | Deploy key with read access to rock-updater; only needed while that is private |

If an update stops for a human: read the issue and the summary of its run, whose file `move` holds the changed patches. Either
fix the patches on beta as `AGENTS.md` describes, or run **Follow upstream** again with "I have read the start-up changes".

## Build it yourself

Linux, the [PebbleOS SDK](https://github.com/coredevices/PebbleOS-SDK) and PebbleOS's [requirements](https://github.com/coredevices/PebbleOS/blob/main/docs/getting_started),
or the image `ghcr.io/coredevices/pebbleos-docker`.

```bash
git clone https://github.com/TheCez/rock-updater
git clone https://github.com/TheCez/pebbleos-kospet-rock && cd pebbleos-kospet-rock
./apply.sh && scripts/setup.sh && scripts/check_all.sh
```

The update file is `build/releases/pt_crisp/rock_pt_crisp_update.zip`; other looks are listed in `scripts/rock_release_all.sh`.

## Credits

[Core Devices](https://github.com/coredevices) and everyone behind PebbleOS, and Google for opening it. [Gordon Williams](https://www.espruino.com)
for Espruino and its bootloader. [jeffmer](https://github.com/jeffmer/WatchApps) (display start sequence), [fanoush](https://github.com/fanoush/ds-d6)
(the Rock's pins and bootloader notes) and [atc1441](https://github.com/atc1441/DaFlasherFiles) (DaFlasher), without whom
this watch would still run only its original firmware. The ports for [Bangle.js 2](https://github.com/deep-gaurav/pebbleos-banglejs2) showed that
PebbleOS runs on this chip.

The heart rate driver, raise to wake and battery curve were written after studying how the watch's original firmware behaves, to make the
hardware work with other software. No original firmware is included. Some comments name notes (`reports/...`) that aren't published.

## Licence

Apache-2.0 (`LICENSE`), as PebbleOS. Except: `drivers/sensor/accel/sc7a20_twist.h`, from Espruino, MPL-2.0 (`LICENSES/MPL-2.0.txt`); the
display's start sequence, from jeffmer's WatchApps, MIT (`LICENSES/MIT-WatchApps.txt`); `boards/rock/rock.dts`, GPL-2.0-only or BSD-2-Clause, as
PebbleOS's other boards. PebbleOS builds contain fonts from upstream's resources whose licence isn't stated there.
