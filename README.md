# ZMK config for the Boardsource Rechteck (`bs_lp_60`)

Personal [ZMK](https://zmk.dev) firmware config for the [Boardsource Rechteck](https://boardsource.xyz/products/Rechteck), a wireless 60% keyboard. It started from Boardsource's [config template](https://github.com/boardsource/Rechtek_zmk_config) and has since grown a custom keymap, a battery-level fix and LED feedback.

## Build and flash

1. Every push and pull request runs the **Build** workflow in GitHub Actions.
2. Open the run and download the artifact named `firmware_<first 7 characters of the commit SHA>`. Unzip it to get `bs_lp_60-zmk.uf2`.
3. Plug the keyboard in over USB and **double-tap the reset button** (under the spacebar). A drive appears.
4. Drag `bs_lp_60-zmk.uf2` onto that drive. The keyboard restarts on its own.

You can also enter the bootloader with a key combo, see [Keymap](#keymap).

## ZMK version

`config/west.yml` pins ZMK to **v0.3** (Zephyr 3.5), and `.github/workflows/build.yml` calls ZMK's v0.3 build workflow. The board definition from Boardsource (`boardsource/Rechtek-zmk-config`) uses the old board format and does not build on ZMK `main` (Zephyr 4.1). Moving to a newer ZMK means converting the board to the new format first.

Both ZMK and the board repo are pinned to exact commits in `config/west.yml` (with the tag or branch each came from in a comment), so a build only changes when that file does. To refresh the pins, use [pin-west](https://github.com/urob/pin-west), for example `uvx pin-west bump`. Note that it moves release-pinned projects to the latest release, so do not bump ZMK until the board builds on the newer version. Zephyr, which ZMK's own manifest pulls in by branch, is pinned by its own `zephyr` entry there; Zephyr's modules and ZMK's other dependencies are already pinned to commits by their own manifests. That entry copies ZMK's list of excluded Zephyr modules (`name-blocklist`), so keep the list in sync when you move to a newer ZMK.

## Keymap

The keymap is `config/bs_lp_60.keymap`. The diagram below is generated from it, and the layers are also sketched in the file's comments. Summary:

![Keymap layers](draw/bs_lp_60.svg)

The combos (bootloader and reset) work on every layer and are drawn once, on Base. To regenerate the diagram after changing the keymap, install [keymap-drawer](https://github.com/caksoylar/keymap-drawer) (`pip install keymap-drawer`) and run `draw/draw.sh`; labels are tuned in `draw/config.yaml`.

| Layer | Purpose | How to reach it |
|---|---|---|
| Base | Normal typing | default |
| Function | F1 to F12, arrows, Home/End, PgUp/PgDn, Insert, Print Screen | hold `Fn` (second from the right on the bottom row) or `Caps`; double-tap to toggle |
| Control | Brightness, volume, mute, media keys | hold `Fn`, then hold the rightmost bottom key (momentary) |
| System | Bluetooth profiles | hold `Fn`, then hold the bottom-row key where Right Gui is (momentary) |

The top-left key on every non-base layer returns to Base. Right Shift turns Backspace into Delete, and `Caps` into Caps Lock.

**Key combos** (all four keys together, within 150 ms, on any layer):
- `LShift` + `RShift` + `RAlt` + `Backspace`: bootloader (flash mode)
- `LShift` + `RShift` + `RAlt` + `Esc`: reset (restart the keyboard)

## Bluetooth

The System layer has `BT0` to `BT4` (profiles 0 to 4) and `BtClr` (clear the current profile's pairing; the LED flashes twice, see below). The keyboard shows up as `bs_lp_60`.

`config/bs_lp_60.conf` raises the radio's transmit power to +8 dBm and turns on ZMK's experimental connection-stability setting, both recommended in ZMK's connection-troubleshooting docs. They have not been measured on this keyboard; if they do not help, or the battery drains noticeably faster, delete the file.

ZMK saves the active profile **60 seconds** after you change it. If you reset or power the keyboard off sooner, it comes back on the previously saved profile.

## LED feedback

The blue LED is driven by a small module in this repo (`src/ble_profile_led.c`, options in `Kconfig`).

| Event | Pattern |
|---|---|
| Boot, reset or wake from deep sleep | One long flash (1 s) |
| Switching to Bluetooth profile 0, 1, 2, 3, 4 | 1, 2, 3, 4, 5 short flashes (150 ms on, 150 ms off) |
| Clearing the current profile's pairing (`BtClr`) | 2 medium flashes (400 ms on, 150 ms off) |
| Reconnecting to the same profile | none |

After a boot flash, the short profile flashes follow a moment later, so you see the keyboard start and which profile it is on. Clearing a profile that has no pairing does nothing, so there is no flash. Timings are set by `CONFIG_BLE_PROFILE_LED_FLASH_MS`, `CONFIG_BLE_PROFILE_LED_CLEAR_MS`, `CONFIG_BLE_PROFILE_LED_BOOT_FLASH` and `CONFIG_BLE_PROFILE_LED_BOOT_MS`.

## Battery level

Boardsource's board file reads the battery on a pin that is also the external-power control pin, so ZMK reported 0%. `config/bs_lp_60.overlay` points it at the pin that works on this keyboard (P0.04), and the notes are in that file. The percentage is ZMK's rough linear estimate between 3.45 V (0%) and 4.2 V (100%). The resistor values in the divider are Boardsource's and have not been confirmed.

## Repository layout

| Path | What it is |
|---|---|
| `config/bs_lp_60.keymap` | The keymap |
| `config/bs_lp_60.overlay` | Devicetree override for the battery pin |
| `config/bs_lp_60.json` | Physical key layout, used by keymap tools |
| `draw/` | Keymap diagram: `draw.sh` regenerates `bs_lp_60.svg` using `config.yaml` |
| `config/west.yml` | ZMK and board dependencies (ZMK pinned to v0.3) |
| `src/`, `CMakeLists.txt`, `Kconfig`, `zephyr/module.yml` | The LED module |
| `build.yaml` | What the workflow builds (`bs_lp_60`) |
| `.github/workflows/build.yml` | Build workflow; names the artifact after the commit |

## Known limits

- The yellow power LED appears not to be controllable from firmware: it is probably wired straight to the power supply or charger. Switching the `ext-power` pin (P0.31) off for a few seconds had no visible effect, and what that pin controls is unknown.
- There is no brightness control for the blue LED; it is fully on or off.
- The board definition comes from Boardsource's repo. It and the Zephyr version ZMK pulls in are pinned to commits, so they only change when you bump them.
