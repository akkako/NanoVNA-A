# NanoVNA-A / NanoVNA-H 2.8" Bare-Metal Firmware

[中文版](README.md)

Bare-metal STM32F072 firmware for the **NanoVNA-H 2.8-inch display version**.
The project is a port of the NanoVNA-H / DiSlord firmware family. ChibiOS has
been removed in favor of a foreground/background main loop, and the firmware
adds a bilingual UI, a USB MSC card reader, an SD-card file browser, and other
changes.

> **Target hardware:** NanoVNA-H with a 2.8-inch 320×240 display and
> STM32F072xB. This build does **not** support the 4.0-inch 480×320
> NanoVNA-H4 / STM32F303 variant.

The original NanoVNA-H hardware was designed by hugen79 and is specified for
effective measurements up to about 1.5 GHz. This firmware allows settings up
to 2 GHz by using Si5351 harmonics, but the usable range, dynamic range, and
accuracy still depend on the RF front-end, calibration, and measurement
conditions.

## 1. Supported Hardware

| Item | Support |
|---|---|
| MCU | STM32F072xB, Cortex-M0, 48 MHz, 128 KB Flash / 16 KB RAM |
| Display | 2.8-inch 320×240, ILI9341 or ST7789, auto-detected at boot |
| Display bus | SPI1 + DMA, double cell buffer |
| Touch | 4-wire resistive touch, ADC analog watchdog |
| Signal source | Si5351-family clock generator (firmware includes Si5351A/MS5351/SJWCH5351 band tables), fundamental and odd-harmonic output |
| Audio / sampling | AIC3204 (TLV320AIC3204) + I2S DMA |
| Storage | microSD (SPI mode + FatFs), file browser and USB MSC |
| USB | USB Full-Speed: CDC virtual serial port + MSC mass storage |
| Other | Lever/button, battery voltage measurement, RTC/backup registers (if the board has an LSE crystal), software DFU |
| Sweep points | 21–101 points |
| Frequency setting | 600 Hz–2 GHz (harmonic mode); usable range depends on the RF front-end and calibration |

Flash layout:

```text
0x08000000 ┌──────────────────────────────┐
           │ 102 KB firmware              │
0x08019800 ├──────────────────────────────┤
           │ 4 × 6 KB calibration slots   │ 26 KB CALDATA
           │ + 2 KB configuration         │
0x08020000 └──────────────────────────────┘
```

## 2. Changes from the Original Firmware

The direct baseline is the NanoVNA-H / DiSlord firmware family; this is not a
from-scratch implementation. Major changes:

### 2.1 Architecture and Build

- **Removed ChibiOS** and switched to a bare-metal foreground/background design:
  - the main loop runs sweep, shell, UI, and LCD rendering in sequence;
  - only CMSIS device headers, the bundled ST USB-FS-Device library, and
    direct-register peripheral drivers are used;
  - I2S DMA, EXTI, ADC, and USB use fixed NVIC priorities.
- Changed the flash layout from 5 calibration slots to **4 slots + a
  configuration page**, freeing 6 KB for firmware. The firmware region grows
  from 96 KB to 102 KB.
- Enabled LTO, `-Os`, and `nano.specs` by default; `dsp.c` and `vna_math.c`
  are built with `-O2`.

### 2.2 UI and Controls

- Added **English / Chinese** UI, switchable in `CONFIG → LANGUAGE`.
- Chinese text uses a 12 px pixel-font subset; ASCII uses 10 px/12 px fonts
  with a black outline for readability.
- Reworked the menu into a hierarchical two-column layout. Menus with more
  than 8 entries use `MORE` pagination; scrolling past the last row advances
  to the next page.
- Pause is now a long press on the lever or touchscreen; `HOLD` is shown in
  the plot area while paused.
- Added `STOP SWEEP ON MENU`.
- Added an anti-aliasing switch under `EXPERT SETTINGS → ADVANCED`; it is off
  by default and is saved automatically when toggled. When enabled, both trace
  lines and the Smith/admittance chart background are anti-aliased.
- Added a "SHOW TIME" option under the advanced menu. It displays the RTC
  time above HOLD as `YY-MM-DD` / `hh:mm:ss` on two aligned lines. It updates
  once per second and is saved with the configuration.
- Added a vertical battery-voltage readout, USB connection indicator, and a
  version/hardware information page.
- Added an SD-card file browser, FAT32 formatting, BMP screenshots, firmware
  export, and command-script loading.
- Touch calibration, long-press timing, language, and other settings are saved.

### 2.3 USB and Storage

- USB CDC virtual serial port remains the only console; the **USART hardware
  console was removed**.
- Added **USB MSC card-reader mode**: the device re-enumerates as a mass
  storage device and the host can read/write the SD card directly.
- The USB serial number is derived from the MCU unique ID. The host may treat
  the device as new, and the COM port number can change.
- Added SD-card FAT32 formatting (hold for 1 second to confirm).
- BMP is the only screenshot format; **TIFF support was removed**. Manual USB
  UID selection was also removed.

### 2.4 Robustness and Fixes

- Calibration/configuration data is validated with field checks and checksums;
  a corrupt `.cal` file cannot overwrite the live configuration.
- Flash erase/program errors are propagated; SD saves check short writes and
  the `f_close()` result.
- S1P/S2P, command scripts, and configuration files accept CR/LF/CRLF and
  report read errors and short reads.
- Added timeouts and state resets for I2C, DSP, USB CDC, and MSC.
- Fixed numeric-keypad suffix underflow, harmonic-table out-of-bounds access,
  format-string bugs, and odd-length USB PMA reads.

### 2.5 Removed Features

- ChibiOS kernel/HAL.
- USART hardware console.
- TIFF screenshot format.
- Manual USB device UID selection.
- The fifth calibration slot.
- Top-level `PAUSE` and all `BACK` menu entries. Pause is a long press, and
  the parent menu or an outside tap returns to the previous level.

### 2.6 Current Build Footprint

| Item | Usage |
|---|---:|
| Flash | 103184 / 104448 B (98.79%) |
| RAM | 15060 / 16384 B (91.92%) |
| Free stack | 1308 B |
| Calibration/config | 26 KB (separate from the firmware image) |

Anti-aliasing is a runtime setting; toggling it does not change Flash or RAM
usage, only the CPU cost of rendering. About 1.23 KB of Flash remains
free.

### 2.7 Recent Changes (2026-12-07)

- Added a runtime anti-aliasing switch covering both traces and the
  Smith/admittance chart background. Fixed color corruption caused by
  applying standard RGB565 blending to the panel-specific pixel layout.
- Added a "SHOW TIME" option that displays `YY-MM-DD` / `hh:mm:ss` above HOLD,
  updates once per second, and is saved with the configuration. HOLD and the
  clock were moved down by 3 px.
- Added a 1 Hz RTC wakeup interrupt so the clock keeps updating while the sweep
  is paused and the main loop is idle.
- Current build: 103184 B Flash, 15060 B RAM, 0 warnings.

## 3. Toolchain and Build Environment

### 3.1 Requirements

- `arm-none-eabi-gcc`: tested with **GNU Arm Embedded Toolchain 10.3.1**
- `make` (GNU Make)
- `dfu-util` (USB DFU flashing, optional)
- SEGGER J-Link (SWD flashing/debugging, optional)
- Python 3 + Pillow (only when regenerating fonts; the TTF files must be downloaded manually)

On Ubuntu/Debian, the basic dependencies can be installed with the commands
below. The distribution toolchain may be older; the ARM GNU Toolchain 10.3.1
is recommended:

```bash
sudo apt install make gcc-arm-none-eabi dfu-util
```

### 3.2 Build

```bash
cd NanoVNA-A_F072
make            # produces build/NanoVNA_A.elf/.hex/.bin
make size       # show Flash/RAM usage
make clean      # remove build/obj
```

Outputs:

```text
build/NanoVNA_A.elf
build/NanoVNA_A.hex
build/NanoVNA_A.bin
```

Anti-aliasing is a runtime setting; no rebuild is needed:

```text
CONFIG → EXPERT SETTINGS → ADVANCED → ANTIALIAS
```

It is off by default and is written to the configuration when toggled. When
enabled, trace edges use RGB565 blending and the Smith/admittance background
uses 2×2 supersampling. Flash/RAM usage is unchanged, but redraw CPU cost
increases; verify rendering smoothness on real hardware before using it
permanently.

On Windows, use Git Bash or MSYS2 and add the toolchain `bin` directory to
`PATH`. On Linux/macOS, install the ARM GNU Toolchain and run the same
commands.

### 3.3 Font Assets and Regeneration (Optional)

> **Note:** Regenerating glyphs requires the Fusion Pixel TTF source fonts. A
> normal build uses the generated `fonts/*.c` files and does not need Python or
> the TTF files; download the fonts manually only when changing the character
> set or regenerating the glyph data.

To regenerate the glyphs (for example, after changing the Chinese character
set), follow these steps:

1. Download the 10 px/12 px monospaced Simplified Chinese fonts from
   [Fusion Pixel Font Releases](https://github.com/TakWolf/fusion-pixel-font/releases):
   - `fusion-pixel-10px-monospaced-zh_hans.ttf`
   - `fusion-pixel-12px-monospaced-zh_hans.ttf`
2. Put both files in the `pixel_fonts/` directory next to the project directory
   (i.e. `firmware/pixel_fonts/`; create it if it does not exist), or update the
   `TTF10`/`TTF12` paths at the top of `tools/gen_font.py`.
3. Install the dependency and regenerate the data:

```bash
python -m pip install pillow
python tools/gen_font.py
```

The script rewrites:

```text
fonts/vna_fonts.h
fonts/font12_data.c
fonts/font10_data.c
fonts/legacy_symbols.c
```

Then run `make clean && make` again. Use and redistribution of the font subsets
must comply with the SIL OFL 1.1 license of Fusion Pixel Font; see Section 5.

## 4. Flashing and Upgrade Notes

### 4.1 Before Upgrading

1. Back up screenshots, S1P/S2P files, calibration files, and scripts from the
   SD card.
2. Record the active calibration slot and important settings.
3. Keep USB power stable. Do not disconnect, power off, or reset during
   flashing.

### 4.2 Entering DFU

Two options:

- Pull BOOT0 high (or fit the BOOT0 jumper) while powering up to enter the
  STM32 system DFU bootloader.
- From the firmware: `CONFIG → EXPERT SETTINGS → DFU → RESET AND ENTER DFU`.

### 4.3 DFU Flashing

```bash
dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D build/NanoVNA_A.bin
```

- `:leave` makes the device leave DFU and reset after programming.
- On Windows, install a WinUSB/libusb driver if the DFU device is not
  recognized. On Linux, check udev permissions.
- **Do not use a full-chip/mass erase.** It would erase the calibration and
  configuration region at `0x08019800..0x0801FFFF`.
- A normal 102 KB firmware download does not overwrite the 26 KB calibration
  region.

### 4.4 SWD/J-Link Flashing (Optional)

The project includes `program.jlink`; J-Flash or OpenOCD can also be used:

```bash
make run
```

Only the firmware region starting at `0x08000000` is written. Again, avoid a
full-chip erase.

### 4.5 First Boot and Calibration Migration

- When upgrading from the old 5-slot firmware, the first boot performs a
  storage-layout migration:
  - old slot 0 is taken over by the new firmware region and is not preserved;
  - old slots 1–4 become new slots 0–3;
  - the auto-load slot record is cleared.
- After upgrading, open `RECALL` and verify the calibration slots. Recalibrate
  and save if necessary.
- It is recommended to save the current calibration and configuration once
  after the upgrade.

### 4.6 USB and SD Card

- The USB serial number is derived from the MCU UID, so the COM port number
  may change after upgrading.
- While USB MSC mode is active, the CDC serial port disappears; it returns
  after exiting MSC.
- In MSC mode, eject the device safely on the host first, then click the
  device button to exit.
- Formatting the SD card erases all data. Do not remove the card during
  formatting or MSC read/write operations.

## 5. Credits and Licenses

### 5.1 This Project

Application sources follow the GPL licensing of the NanoVNA firmware family.
The source headers declare **GNU GPL v3.0 or later (GPL-3.0-or-later)**. This
repository currently has no top-level `LICENSE`/`COPYING` file; the license
notice in each source file is authoritative.

The tree also contains third-party components under their own licenses. Follow
the license notice in each file when using or redistributing them:

- ST USB-FS-Device library (`USB/`): **MCD-ST Liberty SW License Agreement V2**;
- CMSIS headers: **ARM BSD-3-Clause**;
- ChibiOS-derived `board.h`: **Apache-2.0**;
- Fusion Pixel font subsets: **SIL OFL 1.1**.

### 5.2 Third-Party Projects

| Project | Use | License |
|---|---|---|
| [TakWolf/fusion-pixel-font](https://github.com/TakWolf/fusion-pixel-font) | 12 px Chinese / 10 px ASCII pixel fonts and glyph subsets | **Fonts: [SIL OFL 1.1](https://github.com/TakWolf/fusion-pixel-font/blob/master/LICENSE-OFL)**; build tools: [MIT](https://github.com/TakWolf/fusion-pixel-font/blob/master/LICENSE-MIT) |
| [hugen79/NanoVNA-H](https://github.com/hugen79/NanoVNA-H) | NanoVNA-H hardware and firmware baseline | **GPL-3.0-or-later** (declared in source headers; no top-level LICENSE file in the repository) |
| [ttrftech/NanoVNA](https://github.com/ttrftech/NanoVNA) | Original NanoVNA project by edy555 | **GPL-3.0-or-later** (declared in source headers; no top-level LICENSE file in the repository) |

Special thanks to:

- **TakWolf / Pixel Font Studio** for Fusion Pixel Font, which provides the
  Chinese pixel glyphs used here. The fonts are licensed under the SIL Open
  Font License 1.1; retain the copyright and license notices when
  redistributing the firmware or font subsets. The upstream build tooling is
  MIT-licensed.
- **hugen79** for the NanoVNA-H hardware design, firmware, and documentation.
- **edy555 / TTRFTECH** for creating the original NanoVNA project.
- **DiSlord** for continuous improvements to measurement, DSP, UI, and
  calibration; much of this codebase originates from that work.
- **cho45** and all NanoVNA community contributors.

> The authoritative license terms are those in each upstream repository's
> `LICENSE`/`COPYING` files and source headers. This README is a summary and
> does not replace the original license texts.
