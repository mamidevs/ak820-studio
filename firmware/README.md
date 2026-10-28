# AK820 Studio firmware source

This is the **studio-v3.3** source for the AJAZZ AK820 Pro, built on [fpb/qmk_firmware](https://github.com/fpb/qmk_firmware) at commit `8777e05bd03182565052850fab2afd1d34de1e77`. It contains the changed/added keyboard sources as an overlay, a patch against that exact upstream revision, and one small patch to the upstream SN32 LED/matrix driver. It is not a complete QMK checkout.

**studio-v3.2** (the previous snapshot, `source-manifest.json`) is the last image tested on one keyboard, on 11 October 2026. **studio-v3.3** adds game mode and the new home faces. It was built (256 KiB image, SHA-256 `eed4d945…c0f0f8`) and flashed on the same keyboard on 28 October 2026 with SonixFlasherC (flash checksum 0x90c3 verified); the owner reports game mode, the dongle switch and the new screens working. See `validation.json` for what was and was not checked. **No firmware binary, stock firmware, device dump or flasher executable is distributed here.**

## Features and current limits

- A 128×128 color LCD interface with two home faces (clock; battery/route/layout/Studio status), an optional uploaded GIF on the home screen, and an icon menu with eight pages. The Codex/Claude quota rings and pages were removed from the keyboard.
- The companion Studio still sends Codex/Claude usage snapshots over USB Raw HID; the bridge accepts and validates them (protocol unchanged) but the screen no longer draws them anywhere. Only the Studio link state remains visible.
- Fn + knob opens the menu. Knob modes include volume, media, display brightness keys, RGB brightness and zoom shortcuts.
- **Game mode** (Fn + G or the Oyun page; persisted in the keyboard EEPROM block): selects the 2.4 GHz dongle profile on the CH582F and returns to the previous Bluetooth slot on exit; forces the Windows base layer (RAM only) plus Win lock; switches the RGB effect to a solid colour; shows a static "OYUN" face so the LCD, GIF player and clock stay quiet; reads two key rows per LED PWM period; optional Snap Tap / SOCD (last input wins on A/D and W/S, off by default: Valve bans it in CS2). "Oto 2.4G" (default on) also enters/leaves the mode when the route changes to/from the dongle.
- **Latency**: `DEBOUNCE_TYPE = asym_eager_defer_pk` in the studio keymap (presses report on first contact; the stock `sym_defer_g` added a flat 5 ms), and `patches/matrix_fast_scan.diff` decouples the key-row scan from the LED row inside `drivers/led/sn32f2xx.c` (full pass ≈ 2.8 ms instead of ≈ 8 ms; ≈ 1.4 ms in game mode). Rapid trigger is not possible on these mechanical switches. Analysis: [docs/GAME-MODE-ARASTIRMA.md](../docs/GAME-MODE-ARASTIRMA.md).
- On-device RGB controls use the keyboard's existing QMK handlers. The companion's QMK RGB sender is **not implemented**; its controls remain disabled.
- Screen power, sleep duration, connection selection and macOS/Windows layout controls. Some settings are session-only; the existing debounced RGB persistence remains in the upstream keyboard implementation.
- Media playback from the external flash is in the source and Studio can now upload a GIF into the dedicated region (`0xCE0000`, header committed after CRC verification). **This upload path has not been run on hardware yet.** Set `AK820_QMK_MEDIA=0` for Studio to refuse it again.

Reported working on 28 October 2026 (first functional check, no measurements): game mode entry/exit, the software route switch to the dongle, the new home faces. Still open: a scan-rate measurement (`qmk console`), longer ghosting/double-press checks with two rows per period, the GIF upload, the on-screen pairing, host brightness/zoom behaviour across operating systems, and exact LCD performance on other hardware revisions. Compilation and CPU tests do not establish compatibility with another keyboard or panel revision.

## Source map

| Path | Purpose |
|---|---|
| `overlay/keyboards/a_jazz/ak820pro/` | Changed/added v3.3 firmware sources (`app_menu/game_mode.c`, `app_menu/app_socd.c`, `keymaps/studio/config.h` are new) |
| `patches/studio-v3.3.patch` | Applies those changes to the pinned QMK revision |
| `patches/matrix_fast_scan.diff` | QMK-root patch on `drivers/led/sn32f2xx.{c,h}`: decoupled, runtime-adjustable key-row scan |
| `patches/*.diff` (other six) | Upstream ChibiOS-Contrib patches required by this keyboard |
| `source-manifest.json` | Source hashes and image identifier of the last flashed build (v3.2) |
| `upstream.json` | QMK/submodule revisions, patch order and tested toolchain |
| `tests/` | Host CPU tests with no USB/device access |
| `tools/simulator.py` | Interactive simulator using the actual C renderer |
| `tools/make_previews.py` | Rebuilds preview PNGs from fictional host fixtures |
| `tools/generate_assets.py` | Optional font/icon raster generation; source fonts supplied separately |
| `licenses/`, `THIRD_PARTY.md` | Preserved upstream licensing and asset attribution |

The overlay and patch are alternatives: apply the patch **once**; do not also copy the overlay over it.

## CPU tests and screen simulator

Requirements: Python 3, a C99 compiler (Clang was used for the publication checks), and Make. AddressSanitizer and UndefinedBehaviorSanitizer must be available for the default tests. Pillow is only needed to regenerate PNG previews.

From the repository root:

```sh
make -C firmware/tests test
make -C firmware/tests clean
python3 firmware/tools/simulator.py
```

The simulator opens a service at `http://127.0.0.1:8770`; open that address in your browser. It does not connect to a keyboard or send host media keys. All displayed usage percentages and device states are fictional fixtures. The controls are described in its UI.

To regenerate the preview gallery after installing Pillow into your chosen Python environment:

```sh
python3 firmware/tools/make_previews.py
```

![Example screens rendered from fictional fixtures](previews/overview.png)

## Building QMK

Use a separate clean checkout. Install the normal QMK build prerequisites and an Arm GCC toolchain first. The recorded local build used **Arm GNU Toolchain 13.2.Rel1 / GCC 13.2.1**. The commands below select the same upstream source and patch order; the publication audit verified their patches against clean pinned source, but did not download/rebuild the complete ARM toolchain.

Run from the root of this repository:

```sh
AK820_STUDIO_ROOT="$PWD"
git clone https://github.com/fpb/qmk_firmware.git qmk-build
git -C qmk-build checkout --detach 8777e05bd03182565052850fab2afd1d34de1e77
git -C qmk-build submodule update --init --recursive
git -C qmk-build apply --check "$AK820_STUDIO_ROOT/firmware/patches/studio-v3.3.patch"
git -C qmk-build apply "$AK820_STUDIO_ROOT/firmware/patches/studio-v3.3.patch"
git -C qmk-build apply --check "$AK820_STUDIO_ROOT/firmware/patches/matrix_fast_scan.diff"
git -C qmk-build apply "$AK820_STUDIO_ROOT/firmware/patches/matrix_fast_scan.diff"

for patch in hardware_pwm i2c_fallback rtc_lld spi_fifo_pump spi_flash_dma efl_ramtext
do
  git -C qmk-build/lib/chibios-contrib apply --check "$AK820_STUDIO_ROOT/firmware/patches/$patch.diff" || exit 1
  git -C qmk-build/lib/chibios-contrib apply "$AK820_STUDIO_ROOT/firmware/patches/$patch.diff" || exit 1
done

make -C qmk-build a_jazz/ak820pro:studio DASHBOARD_BACKEND=qp LCD_PANEL=v1 SKIP_GIT=yes -j4
```

The critical submodules are `lib/chibios` at `8bd61b804303f1614d574546c2dd735eeabb09f5` and `lib/chibios-contrib` at `5bed8690c4434309e3ab3e14348e70e588eb192f`. All recorded submodule pins are in `upstream.json`. Updating submodules after applying the patches can discard their working-tree changes.

The tested unit used `LCD_PANEL=v1`. Upstream documents another panel orientation/inversion variant selected by `LCD_PANEL=v2`. A successful build is not sufficient to choose the right panel for a different unit.

`matrix_fast_scan.diff` is optional: without it the overlay still builds (`sn32f2xx_set_scan_rows` is a weak reference and game mode skips the scan change), but the key-row scan then keeps the stock ≈ 8 ms pass. After flashing, `qmk console` prints the `matrix scan frequency` (`DEBUG_MATRIX_SCAN_RATE` is on) for a before/after check.

## Updating a keyboard

There is no automatic flashing in this repository. The historical development setup used a reviewed, hash-locked Sonix loader wrapper tied to a specific complete 256 KiB image; those machine-specific wrappers and executables are deliberately excluded.

On the tested custom firmware, **Fn + Esc** enters the bootloader. Finish any active transfer, stop Studio, enter that mode, and verify the expected USB identity before using a separately obtained, compatible loader:

| Mode | Tested USB identity |
|---|---|
| Custom QMK application | `0c45:8009`, release `0100` |
| Sonix bootloader | `0c45:7140` |

On macOS, `system_profiler SPUSBDataType` can be used for a read-only USB inventory. Verify exactly one intended bootloader device. A complete update requires a successful loader checksum/verification result, a zero exit status, and return to the normal QMK USB identity. Then check ordinary typing, knob/menu operation and the Studio handshake.

Boot pads are a recovery option, not the normal Fn + Esc update flow. A stock firmware image matching every hardware revision was **not** established during this project; this repository does not promise a stock rollback image. Keep a separately verified working custom image and its matching loader/checksum record before changing a physical keyboard.

## Validation recorded for publication

On 28 October 2026 (v3.2 publication audit) the source and clean-patch checks passed with ASan/UBSan. The v3.3 game-mode changes were then checked on Windows with GCC 16 (no sanitizers; the CI job on `ubuntu-latest` runs clang with ASan/UBSan):

- Menu/navigation: 10 suites (game page, home faces added).
- Studio bridge: 121 checks.
- Raster: 2,665 checks.
- Idle/redraw behavior: a clock minute re-sends 4 of 16 bands.
- SOCD resolver: new suite, last-input priority and disarm paths.
- `matrix_fast_scan.diff` and `studio-v3.3.patch` apply cleanly to the pinned upstream.

See `validation.json`. These are CPU-only tests; no USB device was accessed and no firmware was flashed.
