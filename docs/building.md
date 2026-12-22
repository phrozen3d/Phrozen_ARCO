# Building the ARCO firmware

Everything is built inside one Docker image (`docker/Dockerfile`, Ubuntu 20.04
arm64), the same distribution the printer's host computer runs. On an Apple Silicon
Mac or an arm64 Linux machine the build is native; on x86_64 Docker uses QEMU
emulation and is slower.

## Quick start

```sh
git clone --recurse-submodules https://github.com/phrozen3d/Phrozen_ARCO.git
cd Phrozen_ARCO
scripts/build-all.sh            # first run builds the image (about 5 minutes)
scripts/package-usb-update.sh   # optional: USB update folder in out/usb/phrozen_dev/
scripts/secret-scan.sh          # check the tree for credentials before pushing
```

`out/` then contains:

| File | Component | Target |
| --- | --- | --- |
| `voronFDM-mks` | screen-app, `BOARD=mks` | Host, MKS RK3328 board |
| `voronFDM-prz` | screen-app, `BOARD=prz` | Host, Phrozen RK3308 board |
| `ota_control` | ota (static binary) | Host |
| `klipper-skipr.bin` | Klipper MCU firmware | Mainboard STM32F407 at `0x0800C000` |
| `arco-leveling.hex` / `.bin` | leveling-board | STM32F103CB at `0x08000000` |
| `SHA256SUMS` | | |

`klipper-skipr.bin` embeds the Klipper version from `git describe`, so clone with full
history and tags (as above, not `--depth 1`) to get byte-identical results.

The build image provides: gcc 9.4, libpng, libjpeg62, libgpiod 1.x, libudev,
OpenSSL, a static libcurl 8.4.0 (HTTPS only), `libwpa_client` built from
wpa_supplicant 2.9, and `arm-none-eabi-gcc` for the microcontrollers. Downloaded
sources are pinned by SHA-256.

## Per component

Open a shell in the build image first:

```sh
docker build --platform linux/arm64 -t arco-build docker/
docker run --rm -it -v "$PWD":/src arco-build bash
```

### screen-app (voronFDM)

```sh
make -C screen-app BOARD=mks        # or BOARD=prz
make -C screen-app BOARD=mks CFLAGS="-O0 -g"   # debug build, same flags as the original Makefile
```

`BOARD` sets `MAIN_VERSION` in `src/Global.h` (home directory `/home/mks` or
`/home/prz`, USB handling). The binary links dynamically against libpng16, libjpeg62
and libgpiod2, which are present on the printer.

### ota (ota_control)

```sh
make -C ota
```

Produces a static binary. Device credentials are read at run time; see
[ota/README.md](../ota/README.md). `-DTEST_VER=1` points it at Phrozen's staging
server instead of production.

### Leveling board

```sh
make -C leveling-board
```

The GCC build uses `leveling-board/gcc/STM32F103XB_FLASH.ld` and the CMSIS startup
file. The original Keil MDK project is kept in `leveling-board/MDK-ARM/`.

Flash with an ST-Link connected to the board's SWD header:

```sh
st-flash --format ihex write out/arco-leveling.hex
```

### Mainboard MCU

The ARCO mainboard MCU is the STM32F407VET6 on an MKS SKIPR board: 8 MHz crystal,
USB on PA11/PA12, MKS 48 KiB bootloader. `config/klipper-mcu-skipr.config` holds
these settings:

```sh
cp config/klipper-mcu-skipr.config klipper/.config
make -C klipper olddefconfig
make -C klipper            # klipper/out/klipper.bin
```

Flash with an ST-Link on the SWD header. Write to `0x0800C000` so the bootloader
stays intact:

```sh
st-flash write klipper/out/klipper.bin 0x0800C000
```

After flashing, the board shows up as `/dev/serial/by-id/usb-Klipper_stm32f407xx_<id>-if00`;
put that path in `printer_MCU.cfg`.

### Touch screen (hmi)

`hmi/FDM-ARCO.HMI` is a project for the TJC USART HMI editor (Windows). Open it in
the editor, compile, and rename the output to `FW_Arco-HMI_H11I11_V<version>_TJC.tft`.
The printer installs any file whose name contains `_H11I11_` from the USB update folder.

### Klipper plugin (phrozen_dev)

The plugin lives in the `klipper` submodule at `klippy/extras/phrozen_dev/` and is
plain Python. `scripts/build-all.sh` runs a syntax check; `scripts/package-usb-update.sh`
packs it with the freshly built binaries into `phrozen_dev.zip`.

## Continuous integration

`.github/workflows/build.yml` runs on every push and pull request:

1. **secret-scan**: gitleaks with the project rules in `.gitleaks.toml`. The job
   fails if anything that looks like a credential is found.
2. **build**: `scripts/build-all.sh` and `scripts/package-usb-update.sh` on a native
   arm64 runner. The `out/` folder is uploaded as a build artifact.

## Credentials

No credentials are stored in this repository. Values that differ per printer or
belong to Phrozen's servers are read on the printer at run time:

| What | Where on the printer |
| --- | --- |
| OTA API token | `/etc/phrozen/ota_token` (or `PRZ_OTA_TOKEN`) |
| OTA signing key | `/etc/phrozen/ota_private_key.pem` |
| frp remote-support settings | `/etc/phrozen/frp.env` (`FRP_SERVER_ADDR`, `FRP_TOKEN`) |
| Mainboard USB id | `printer_MCU.cfg` |

Run `scripts/secret-scan.sh` before every push.
