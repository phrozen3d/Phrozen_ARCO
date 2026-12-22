# Verification report

Status of the open-source ARCO firmware against the official **V1.9.9** release.
Builds and checks were run with `scripts/build-all.sh` in the Docker image
from `docker/Dockerfile` (Ubuntu 20.04 arm64).

## Summary

| Component | Builds | Matches official firmware | Tested on a printer |
| --- | --- | --- | --- |
| screen-app (voronFDM) | Yes, both boards | Matches **V1.9.7**; V1.9.9 has changes not in this source | No |
| ota (ota_control) | Yes | Older than the V1.9.9 binary | No |
| Klipper `phrozen_dev` plugin | Syntax check passes | Identical to V1.9.9, except removed credentials | No |
| Klipper MCU firmware (SKIPR) | Yes | Settings match the board schematic and MKS firmware | No |
| Leveling board | Yes (GCC) | RAM usage equal to the Keil build | No |
| Touch screen (hmi) | Not built (TJC editor) | Not confirmed against V25098 | No |
| Configuration | n/a | V1.9.9 files | No |

The firmware has **not been run on a printer yet**. Section "Hardware tests" lists
what must pass before a release.

## What was verified

### Reproducible build

Two clean runs of `scripts/build-all.sh` produced byte-identical files (SHA-256 of all
six artifacts equal).

### screen-app

- The function list of our build (compiled with the original flags, `-O0 -g`) was
  compared with the official V1.9.7 `voronFDM`. All 289 functions in the official binary
  are present in ours; the only additions are the statically linked `wpa_ctrl`
  functions. The source therefore corresponds to V1.9.7.
- Against the official V1.9.9 binary, 116 functions differ (for example
  `UDSClient_ReconnectAfterUpgrade`, `log_states_get_system_status`) and about 350 log
  strings are missing. **The V1.9.8–V1.9.9 changes to voronFDM are not in this source.**
  The V1.9.9 change log lists them (AMS version polling, update start-up order,
  copy-progress screen, log reduction).
- Shared libraries required: `libpng16.so.16`, `libjpeg.so.62`, `libgpiod.so.2`, libc,
  the same set as the official binary (`libwpa_client` is linked statically).
- Both builds start in a container without network and keep running while they retry
  the Moonraker connection.

### ota

- The source differs from the V1.9.9 binary (function `curl_get_func` was renamed
  `ota_http_curl_GET_method`; endpoints changed). It is an earlier version.
- Hard-coded credentials were removed: an API token (7 places) and two RSA private
  keys. They are now read from files on the printer (see `ota/README.md`).
- The default endpoint was switched from the staging server to production
  (`TEST_VER=0`), as in the official binary.
- The binary starts without credentials and without network, and keeps running.
- Known issue kept as is: TLS certificate verification is disabled
  (`CACERT_VERIFY 0` in `src/api/ota.c`).

### Klipper plugin

- `klippy/extras/phrozen_dev` in the klipper submodule was compared file by file with
  the plugin inside the official V1.9.9 package. After aligning `base.py` and `cmds.py`
  and adding `serial-screen/soft_shutdown.sh`, the only differences are the removed
  frp credentials and components that are not open source.
- All `.py` files compile with Python 3.8. The printer runs Python 3.7.

### Klipper MCU firmware

- `config/klipper-mcu-skipr.config`: STM32F407, 48 KiB bootloader, 8 MHz crystal, USB on
  PA11/PA12.
- Crystal and USB pins confirmed in the MKS SKIPR V1.0 schematic (Y4 8 MHz on OSC-IN;
  USB_D-/D+ on PA11/PA12). The Z stepper pins in the schematic match `printer.cfg`.
- The bootloader size was confirmed from MKS's own `mks_skipr.bin`: its reset vector is
  at `0x0800D7D1`, inside an application that starts at `0x0800C000`.
- USB (not UART) is confirmed by the device name in `printer_MCU.cfg`
  (`usb-Klipper_stm32f407xx_…`). MKS's generic firmware uses UART; the ARCO does not.
- Built image: initial stack pointer `0x20020000`, reset vector `0x0800C1F9`.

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
- The same rules detect the credentials in the original sources (7 token headers and
  2 private keys in the OTA source, 7 frp entries in the V1.9.9 plugin). This shows the
  rules work.
- Remaining finding inside the plugin: `serial-screen/run_clear.sh` and
  `serial-screen/update_port.exp` contain the factory sudo password of the MKS system
  image. They depend on it and were not changed.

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
- [ ] `FDM_TEST.gcode` prints completely with the same quality as V1.9.9
- [ ] Pause, resume, cancel
- [ ] Power-loss recovery
- [ ] Filament cutter and filament runout detection
- [ ] Fluidd reachable and in sync with the screen
- [ ] Online update disabled cleanly without credentials; works with provisioned credentials
- [ ] Reinstalling the official V1.9.9 package restores the original state
- [ ] Mainboard MCU flashed with `klipper-skipr.bin` connects at `/dev/serial/by-id/usb-Klipper_stm32f407xx_*`
- [ ] Leveling board flashed with `arco-leveling.hex` gives the same probe results as the Keil build
- [ ] `hmi/FDM-ARCO.HMI` compiled in the TJC editor matches the official V25098 screen

The relevant items of the internal test list "ARCO及多色套件固件重点测试项" also apply.
