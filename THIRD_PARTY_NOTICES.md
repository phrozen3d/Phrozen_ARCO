# Third-party notices

The repository license ([GNU AGPL v3](LICENSE.txt)) covers Phrozen's own code. The
following third-party components keep their original licenses.

## In this repository

| Component | Location | License |
| --- | --- | --- |
| Eclipse Paho MQTT C client | `ota/third_party/paho-mqtt/` | EPL-2.0 or EDL-1.0 (`LICENSE`, `epl-v20`, `edl-v10` there) |
| cJSON (Dave Gamble and contributors) | `screen-app/src/cJSON.*`, `ota/src/api/cJSON.*` | MIT (header in each file) |
| wpa_ctrl.h (Jouni Malinen) | `screen-app/src/lib/wpa_ctrl.h` | BSD-3-Clause |
| STM32F1 HAL driver (STMicroelectronics) | `leveling-board/Drivers/STM32F1xx_HAL_Driver/` | BSD-3-Clause (`LICENSE.txt` there) |
| CMSIS core and device headers (Arm, STMicroelectronics) | `leveling-board/Drivers/CMSIS/` | Apache-2.0 (`LICENSE.txt` there) |
| CMSIS-DSP headers (Arm) | `leveling-board/Middlewares/ST/ARM/DSP/Inc/` | Apache-2.0 (header in each file) |
| SEGGER RTT (SEGGER Microcontroller) | `leveling-board/USER/SEGGER_RTT*` | BSD-style (header in each file) |
| Fluidd | `fluidd/` | GPL-3.0 |

## Submodules

| Component | License |
| --- | --- |
| [phrozen3d/klipper](https://github.com/phrozen3d/klipper) (Klipper and the `phrozen_dev` plugin) | GPL-3.0 |
| [phrozen3d/moonraker](https://github.com/phrozen3d/moonraker) | GPL-3.0 |

## Downloaded at build time (docker/Dockerfile)

| Component | Version | License |
| --- | --- | --- |
| curl / libcurl | 8.4.0 | curl license (MIT-style) |
| wpa_supplicant (`wpa_ctrl.c`, `os_unix.c` only) | 2.9 | BSD-3-Clause |
| Ubuntu 20.04 packages (gcc, OpenSSL, libpng, libjpeg62, libgpiod, libudev, arm-none-eabi-gcc, newlib) | focal | their respective licenses |

`ota_control` is linked statically against libcurl and OpenSSL 1.1.1 (OpenSSL license /
SSLeay license).
