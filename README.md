#  <p><img align="left" src="other/PhrozenLogo.ico" width="40"> Phrozen ARCO</p>

Phrozen ARCO is a CoreXY FDM 3D printer built on [Klipper](https://www.klipper3d.org/).
This repository holds the open-source firmware of the ARCO (single-color), the
tools to build it reproducibly, and the documentation to install it.

> **Version:** this repository corresponds to the official ARCO firmware **V1.9.7**
> (2026-03-13), the newest release for which the complete source is available. The
> latest official release is V1.9.9; V2.0.0 was never released. Nothing built from this
> repository has been tested on a printer yet. See [docs/verification.md](docs/verification.md).

## What runs on an ARCO

| Component | Runs on | Source | Output |
| --- | --- | --- | --- |
| [screen-app](screen-app/) (`voronFDM`) | Host computer (aarch64 Linux) | C | Touch-screen backend: UI, Wi-Fi, USB, print control |
| [hmi](hmi/) | TJC touch screen | TJC editor project | `FW_Arco-HMI_H11I11_*.tft` |
| [ota](ota/) (`ota_control`) | Host computer | C | Online firmware update service |
| [klipper](https://github.com/phrozen3d/klipper) (submodule) | Host + mainboard MCU | Python / C | Motion control, plus the `phrozen_dev` plugin |
| [moonraker](https://github.com/phrozen3d/moonraker) (submodule) | Host computer | Python | Web API used by the screen app and Fluidd |
| [fluidd](fluidd/) | Browser | prebuilt | Web interface |
| [leveling-board](leveling-board/) | STM32F103 leveling sensor board | C | `arco-leveling.hex` |
| [config](config/) | Host computer | Klipper config | `printer.cfg`, macros, MCU build settings |

How the parts talk to each other: [docs/architecture.md](docs/architecture.md).

## For printer owners

Install or update the firmware from a USB drive:
[docs/user-guide.md](docs/user-guide.md) (繁體中文: [docs/zh-TW/user-guide.md](docs/zh-TW/user-guide.md)).

## For developers

```sh
git clone --recurse-submodules https://github.com/phrozen3d/Phrozen_ARCO.git
cd Phrozen_ARCO
scripts/build-all.sh            # builds everything in Docker, results in out/
scripts/package-usb-update.sh   # turns out/ into a USB update folder
```

Details, per-component builds and flashing: [docs/building.md](docs/building.md).

## Repository layout

```
screen-app/        voronFDM source (C) and Makefile
hmi/               touch-screen UI project (TJC editor)
ota/               ota_control source; third_party/paho-mqtt (Eclipse Paho)
leveling-board/    STM32F103 firmware: GCC Makefile, original Keil project in MDK-ARM/
config/            printer.cfg, printer_MCU.cfg, macros, klipper-mcu-skipr.config
klipper/           submodule: phrozen3d/klipper (includes klippy/extras/phrozen_dev)
moonraker/         submodule: phrozen3d/moonraker
fluidd/            prebuilt Fluidd web UI
docker/            reproducible build environment
scripts/           build-all.sh, package-usb-update.sh, secret-scan.sh
docs/              architecture, user guide, building, verification
```

## License

Unless a file or directory states otherwise, this repository is licensed under the
[GNU AGPL v3](LICENSE.txt). Third-party code keeps its own license; see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Reporting issues

Use [GitHub Issues](https://github.com/phrozen3d/Phrozen_ARCO/issues). Please include the
firmware version (Settings → About on the printer) and, if possible, `klippy.log`.
Do not post logs that contain your Wi-Fi password or device credentials.
