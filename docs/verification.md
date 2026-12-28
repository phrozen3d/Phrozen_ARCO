# Verification report

This repository corresponds to the official ARCO firmware **V1.9.9** as offered for
download (package dated 2026-04-09), the latest official release. Only released firmware is published here.
All checks were run with `scripts/build-all.sh` in the Docker image from
`docker/Dockerfile` (Ubuntu 20.04 arm64).

## Summary

| Component | Builds | Compared with official V1.9.9 | Tested on a printer |
| --- | --- | --- | --- |
| screen-app (voronFDM) | Yes, both boards | All functions of the official binary present | No |
| ota (ota_control) | Yes | All 461 application functions present; only credential loading added | No |
| Klipper `phrozen_dev` plugin | Syntax check passes | Identical, except removed credentials | No |
| USB update package | Yes | Identical, except removed credentials and our own binaries | No |
| Klipper MCU firmware (SKIPR) | Yes | Settings match the board schematic and MKS firmware | No |
| Leveling board | Yes (GCC) | RAM usage equal to the Keil build | No |
| Touch screen (hmi) | Not built (TJC editor) | Not confirmed against V25098 | No |
| Configuration | n/a | Identical (`printer.cfg` V25271) | No |
| AMS unit firmware | Not included | Source of the released V25328 not yet published | No |

Nothing built from this repository has **run on a printer yet**. The section
"Hardware tests" lists what must pass before a release.

## Version relationship

| Component | Version in V1.9.9 | Source here |
| --- | --- | --- |
| Screen app (`voronFDM`) | `FW_VERSION 25099` | `screen-app/` |
| OTA (`ota_control`) | `16.16.25099` | `ota/` |
| Klipper plugin | V1.9.9 | klipper branch `arco-v1.9.9` |
| Screen firmware | V25098 | `hmi/` (not confirmed) |
| Configuration | V25271 | `config/` |
| AMS firmware | V25328 | not yet published |

Tag `v1.9.7-oss.3` remains available for the earlier V1.9.7-based release.

## Verify it yourself

Requires Docker (about 10 minutes the first time).

```sh
git clone --recurse-submodules --branch v1.9.9-oss.1 https://github.com/phrozen3d/Phrozen_ARCO.git
cd Phrozen_ARCO
scripts/build-all.sh            # must end with "== done"
cat out/SHA256SUMS              # compare with the table below
scripts/package-usb-update.sh   # must print "USB update folder ready"
scripts/secret-scan.sh          # must print "no leaks found"
```

Expected `out/SHA256SUMS` for tag `v1.9.9-oss.1` (a different commit changes the
`voronFDM` and `klipper-skipr.bin` hashes, because both embed the git version):

| File | SHA-256 |
| --- | --- |
| `arco-leveling.bin` | `70145107e8dc87c9293b435b9a029cff43400513c730d7d90e6894091753fdeb` |
| `arco-leveling.hex` | `ac2045fbdf0255970a9ad489f4fd30eb09147e21e10c172d696f25975c005103` |
| `klipper-skipr.bin` | `1166da83bfd6ee7d055bebb76d903f9aad94dfc90aeeaf867684b6e4ba821fef` |
| `ota_control` | `4f1039fb4a9840bbc56cf29a5599f139114e17eaeac70b8d052c6068282bbfe2` |
| `voronFDM-mks` | `777d023037bbe1ccd0574710196a24b03374f3da1da2bb8e6d995c5698ec037e` |
| `voronFDM-prz` | `77ab931656c14c571e6b052ddc752bd760aa8d7ace24765bece86d2af07f9758` |

## What was verified

### Reproducible build

Two clean runs of `scripts/build-all.sh` produced byte-identical files (SHA-256 of all
six artifacts equal). A fresh `git clone --recurse-submodules` from GitHub produced the
same files. `klipper-skipr.bin` embeds the klipper `git describe` version, so it changes
with the submodule commit and needs a clone with tags (not shallow).
The V1.9.9 screen app logs its build date (`__DATE__`/`__TIME__`); `screen-app/Makefile`
sets `SOURCE_DATE_EPOCH` to the commit time so the date does not change between builds.

### screen-app

- The source is commit `5269ebac` ("版本1.9.9发布", 2026-04-10) of Phrozen's internal
  repository. Built for the MKS board with the original flags (`-O0 -g`), every
  function of the official V1.9.9 `voronFDM` is present. Compared instruction by
  instruction (addresses normalised), all functions are identical except:
  - `main`, `uart_pthread_dispatch_cmd` and `utils_UsbUpdateCFG`, which contain the
    calls added by this project (firmware record, diagnostics bundle, configuration
    history);
  - functions that differ only by linker veneers and `adrp`/`adr` selection, which also
    differ when the unmodified commit is built.
- Additions: the statically linked `wpa_ctrl` functions, `src/fw_provenance.c`,
  `src/diag_export.c` and `src/cfg_archive.c`. The version string is `1.9.9-oss` so the
  build can be told apart from the official one; the numeric `FW_VERSION` (25099) is
  unchanged.
- Shared libraries required: `libpng16.so.16`, `libjpeg.so.62`, `libgpiod.so.2`, libc,
  the same set as the official binary (`libwpa_client` is linked statically).
- Both builds start in a container without network and keep running while they retry
  the Moonraker connection.

### ota

- Same source commit. The build output stored in that commit is byte-identical to the
  `ota_control` of the official V1.9.9 package.
- Built with `-O0`, our binary contains all 461 application functions of the official
  one. Added: `prz_read_file`, `prz_ota_token`, `prz_append_token_header`,
  `prz_private_key_pem` (credential loading).
- Hard-coded credentials were removed: an API token (7 places) and an RSA private
  key. They are now read from files on the printer (see `ota/README.md`).
- The default endpoint was switched from the staging server to production
  (`TEST_VER=0`), as in the official binary.
- The binary starts without credentials and without network, and keeps running.
- Known issue kept as is: TLS certificate verification is disabled
  (`CACERT_VERIFY 0` in `src/api/ota.c`).

### Klipper plugin and USB update package

- The plugin on klipper branch `arco-v1.9.9` was compared file by file with
  `phrozen_dev.zip` of the V1.9.9 package offered for download (2026-04-09). Differences: our `voronFDM`,
  `voronFDM-arm-mks`, `voronFDM-arm-prz` and `ota_control`; frp scripts without
  credentials; components that are not open source; developer note files.
- All `.py` files compile with Python 3.8. The printer runs Python 3.7.

### Configuration

- `config/printer.cfg`, `printer_gcode_macro.cfg` and `printer_MCU.cfg` are the files of
  the official V1.9.9 package; only the mainboard USB id in
  `printer_MCU.cfg` is replaced by a placeholder.

### Klipper MCU firmware

- `config/klipper-mcu-skipr.config`: STM32F407, 48 KiB bootloader, 8 MHz crystal, USB on
  PA11/PA12.
- Crystal and USB pins confirmed in the MKS SKIPR V1.0 schematic (Y4 8 MHz on OSC-IN;
  USB_D-/D+ on PA11/PA12). The Z stepper pins in the schematic match `printer.cfg`.
- The bootloader size was confirmed from MKS's own `mks_skipr.bin`: its reset vector is
  at `0x0800D7D1`, inside an application that starts at `0x0800C000`.
- USB (not UART) is confirmed by the device name in `printer_MCU.cfg`
  (`usb-Klipper_stm32f407xx_…`). MKS's generic firmware uses UART; the ARCO does not.
- Built image: initial stack pointer `0x20020000`, reset vector inside the application
  area at `0x0800C000`.

### Leveling board

- Builds with `arm-none-eabi-gcc`: flash 14,904 B, RAM 12,664 B. The original Keil
  build: ROM 19,040 B, RAM 12,800 B. Flash is smaller because of `-Os` and section
  garbage collection.
- Reset vector `0x080038E9`, stack pointer `0x20005000` (top of 20 KB RAM).
- The source changes needed for GCC are listed in `leveling-board/README.md`. They are
  meant to leave behaviour unchanged, but GCC and Keil generate different code, so the
  sensor timing must be tested on hardware.

### Credentials

- `scripts/secret-scan.sh` (gitleaks with the rules in `.gitleaks.toml`) finds nothing
  in this repository.
- The same rules detect the credentials in the original V1.9.9 OTA source (9 findings:
  token headers and the private key). This shows the rules work.
- Remaining finding inside the plugin: `serial-screen/run_clear.sh` and
  `serial-screen/update_port.exp` contain the factory sudo password of the MKS system
  image. They depend on it and were not changed. Since V1.9.9, `screen-app/src/main.c`
  uses the same factory password to copy `soft_shutdown.sh`; that line is allowlisted
  in `.gitleaks.toml`.

## Hardware tests

Run on one MKS-board ARCO and one Phrozen-board ARCO, without AMS. Compare against the
official V1.9.9 firmware on the same printer.

- [ ] USB update with `out/usb/phrozen_dev` installs and the printer restarts to the home screen
- [ ] Screen: all pages open, touch works, temperatures and progress update
- [ ] Wi-Fi scan and connect from the screen
- [ ] USB drive: file list, thumbnails, print from USB, copy to local storage
- [ ] Print history and reprint
- [ ] Homing, auto-leveling (leveling board), bed mesh
- [ ] Resonance compensation (ADXL345)
- [ ] `FDM_TEST.gcode` prints completely with the same quality as the official V1.9.9
- [ ] Pause, resume, cancel
- [ ] Power-loss recovery
- [ ] Filament cutter and filament runout detection
- [ ] Fluidd reachable and in sync with the screen
- [ ] **Error Log** with a USB drive writes `klippy.log` and a complete `phrozen_diag_*` folder (logs, `*.cfg`, configuration history, firmware records, `manifest.txt`)
- [ ] Configuration history: after editing `printer.cfg` and then installing an official package over USB, the edited version is still in the history
- [ ] Online update disabled cleanly without credentials; works with provisioned credentials
- [ ] Reinstalling an official package restores the original state
- [ ] Mainboard MCU flashed with `klipper-skipr.bin` connects at `/dev/serial/by-id/usb-Klipper_stm32f407xx_*`
- [ ] Leveling board flashed with `arco-leveling.hex` gives the same probe results as the Keil build
- [ ] `hmi/FDM-ARCO.HMI` compiled in the TJC editor matches the official V25098 screen

The relevant items of the internal test list "ARCO及多色套件固件重点测试项" also apply.
