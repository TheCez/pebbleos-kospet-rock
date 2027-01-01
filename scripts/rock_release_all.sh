#!/bin/bash
# Builds every Kospet Rock PebbleOS variant into build/releases/<name>/ with matching file names.
# Usage: rock_release_all.sh [name...]   (default: all)
#   pt_crisp    Pebble Time mode (144x168 colour), nearest + thin strokes 2 px  (default choice)
#   pt_crisp_flashpm  pt_crisp with external flash power-down at idle (experimental battery)
#   pt_smooth   Pebble Time mode, averaged in-between pixels (softer)
#   pt_nearest  Pebble Time mode, plain nearest
#   pt_sharp    Pebble Time mode, averaged in motion, sharp redraw once still
#   pt2_color   Pebble Time 2 mode (200x228 colour, Emery)
#   bw          Black and white (144x168, Pebble 2 class)
# Each mode has its own resource pack: provision the matching one when switching between pt*,
# pt2_color and bw (the pt* variants share one pack).
set -euo pipefail
REAL_HOME="$HOME"; P="$(cd "$(dirname "$0")/.." && pwd)"; W="$P/worktrees/core-build"; S="$P/build/sysroot"
export HOME="$P/.home" TMPDIR="$P/.tmp" PATH="$P/.venv/bin:$S/usr/bin:$S/usr/lib/llvm-18/bin:$PATH"
export LD_LIBRARY_PATH="$S/usr/lib/x86_64-linux-gnu:$S/usr/lib/llvm-18/lib:${LD_LIBRARY_PATH:-}"
# PebbleOS SDK 0.1.21 (64-bit time_t), as SDK_VERSION asks since the 2026-12 rebase
. "$P/.sdk-0.1.21/env.sh"

PT="-DCONFIG_PLATFORM_BASALT=y -DCONFIG_PLATFORM_FLINT=n"
flags() {
  case "$1" in
    pt_crisp) echo "$PT -DCONFIG_DISPLAY_SITRONIX_ST7789_CRISP=y" ;;
    pt_crisp_flashpm) echo "$PT -DCONFIG_DISPLAY_SITRONIX_ST7789_CRISP=y -DCONFIG_BOARD_ROCK_FLASH_IDLE_PM=y" ;;
    pt_smooth) echo "$PT -DCONFIG_DISPLAY_SITRONIX_ST7789_HALFSTEP=y" ;;
    pt_nearest) echo "$PT" ;;
    pt_sharp) echo "$PT -DCONFIG_DISPLAY_SITRONIX_ST7789_HALFSTEP=y -DCONFIG_DISPLAY_SITRONIX_ST7789_HALFSTEP_SHARP=y -DCONFIG_DISPLAY_SITRONIX_ST7789_HALFSTEP_SETTLE=y" ;;
    # (app RAM for the Rock in this mode: pebble/Kconfig, BOARD_ROCK && PLATFORM_EMERY)
    # no flash for heart rate below 0xF5000 in this mode (2026-11-25)
    pt2_color) echo "-DCONFIG_PLATFORM_EMERY=y -DCONFIG_PLATFORM_FLINT=n -DCONFIG_SENSOR_PPG=n -DCONFIG_SERVICE_ACTIVITY_HR_WEAR_GATE=n" ;;
    bw) echo "" ;;
    *) echo "unknown variant $1" >&2; exit 1 ;;
  esac
}

NAMES=("$@"); [ ${#NAMES[@]} -gt 0 ] || NAMES=(pt_crisp pt_crisp_flashpm pt_smooth pt_nearest pt_sharp pt2_color bw)
for n in "${NAMES[@]}"; do
  B="$W/build/release_$n"; O="$P/build/releases/$n"
  echo "== $n"
  ( cd "$W" && rm -rf "$B" && pbl configure --board rock -b "$B" pebble/apps/normal $(flags "$n") >/dev/null && pbl build -b "$B" > "$P/build/logs/build_$n.log" || { grep -E "error:|overflow|region" "$P/build/logs/build_$n.log"; exit 1; } )
  rm -rf "$O"
  HOME="$REAL_HOME" ROCK_BUILD="$B" ROCK_OUT="$O" bash "$P/scripts/make_rock_release.sh" > "$P/build/release_$n.pkg.log"; grep -E "RAM_LAYOUT|DFU_OK" "$P/build/release_$n.pkg.log"
  bash "$P/scripts/check_device_parents.sh" "$O/pebbleos_rock.elf"
  ( cd "$O"
    mv pebbleos_rock_dfu.zip "rock_${n}_dfu.zip"
    mv system_resources.pbpack "rock_${n}_resources.pbpack"
    mv provision_resources_espruino.js "rock_${n}_provision_resources.js"
    [ -f check_resources_espruino.js ] && mv check_resources_espruino.js "rock_${n}_check_resources.js"
    mv pebbleos_rock_app.hex "rock_${n}_app.hex"; mv pebbleos_rock.elf "rock_${n}.elf"; mv pebbleos_rock.bin "rock_${n}.bin"
    # One file with firmware and assets for the Rock Updater app. Its version is the one the firmware
    # reports. pt2_color's assets are too large for one DFU image: Espruino script only.
    if HOME="$REAL_HOME" bash "$P/asset_installer/build.sh" "rock_${n}_resources.pbpack" "rock_${n}_assets_dfu.zip" > "$P/build/release_$n.assets.log" 2>&1; then
      rm -f "rock_${n}_assets_dfu.elf"
      HOME="$REAL_HOME" bash "$P/../kospet_rock_updater/switcher/build.sh" 0 "rock_${n}_dfu.zip" "$P/build/store_$n.zip"
      python3 "$P/scripts/make_update_bundle.py" "$n" "$(git -C "$W" describe --always --dirty)" \
        "rock_${n}_dfu.zip" "rock_${n}_assets_dfu.zip" "rock_${n}_resources.pbpack" "$P/build/store_$n.zip" "rock_${n}_update.zip"
    elif grep -q "region .FLASH. overflowed" "$P/build/release_$n.assets.log"; then
      echo "NO_BUNDLE $n: the assets are too large for one DFU image"
    else
      tail -5 "$P/build/release_$n.assets.log"; exit 1
    fi
    rm -f SHA256SUMS; sha256sum rock_* > SHA256SUMS
    grep -E "zip|resources.pbpack" SHA256SUMS )
done
