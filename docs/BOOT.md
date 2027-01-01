# Start-up: what has gone wrong on real watches

The Rock has no reset button and no debug port. The Espruino bootloader at `0xF8000` starts any application at `0x26000` whose checksum is
right, and doesn't always start the watchdog. Each item below hung or blanked a watch once; a check or a rule now stands for it.

1. **Clock.** There is no 32 kHz crystal. The low-frequency clock must be the internal RC one (`CONFIG_CLK_NRF52_LFCLK_RC`). Waiting for a
   crystal never ends.
2. **Clock calibration.** Every start follows a soft reset out of Espruino or the bootloader, which may leave the RC calibration stuck: then
   the kernel tick and the watchdog stand still. `drivers/clk/nrf52.c` runs the high-frequency crystal first to free it. Keep that order.
3. **Watchdog.** It must run from the first moment, or a later hang has no way out (`CONFIG_WATCHDOG`, `drivers/watchdog/nrf5.c`). Its escape
   to update mode is what rescues a watch whose firmware hangs.
4. **Parents.** A device on a bus must name the bus as its parent, or it starts before the bus and is "not present": backlight on, screen
   blank. `scripts/check_boot.py` looks at the built file.
5. **Device order.** `boot/device_order.txt` is the order of the last known good firmware. Upstream may add devices; ours must keep their order.
6. **Motion interrupt.** Asking for the SC7A20's interrupt while devices start hung the flash controller's start. It is asked for on first use.
7. **Display.** The first SPI transfer needs data in RAM: the chip's DMA can't read flash. SPIM3 needs high drive, and the sensor power pin on.
8. **External flash.** Espruino leaves it in deep sleep: wake it (`0xAB`) before anything else.
9. **RAM.** App and worker RAM must sit on MPU subregion borders. `scripts/check_rock_ram_layout.py`.
10. **Registers that belong to the bootloader.** Never write UICR. `GPREGRET` = 1 and a reset means "go to update mode".
11. **Assets.** The firmware only starts normally with its own assets; the update file carries both, and the app checks them.
12. **Bluetooth address.** PebbleOS uses the factory address + 2, Espruino the factory one, update mode + 1. The same address twice breaks the
    phone's pairing at every switch.

## Recovery

Hold POWER about 6 seconds for update mode (`DfuTarg`), then Rock Updater or nRF Connect. If the screen stays dark: let the battery run
empty, hold POWER, connect the charger, and release POWER within two seconds.

## Trying a new build on a watch

Starts and shows a face; buttons, touch and raise to wake; reconnects to the phone without pairing again; notifications, music and artwork;
heart rate; battery level; restart once more; switch to Espruino and back. Leave it running overnight before calling it good.
