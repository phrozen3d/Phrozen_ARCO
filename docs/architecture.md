# ARCO firmware architecture

The ARCO is a Klipper printer with a custom touch-screen stack. A small aarch64
Linux computer (the *host*) runs Klipper, Moonraker, the screen backend
`voronFDM` and the update service `ota_control`. Klipper drives the mainboard
MCU over USB and the toolhead board over UART.

```mermaid
flowchart TB
    subgraph host["Host computer · aarch64 Linux (MKS RK3328 or Phrozen RK3308 board)"]
        voron["voronFDM<br/>screen-app/"]
        ota["ota_control<br/>ota/"]
        moon["Moonraker<br/>moonraker/"]
        klip["Klipper + phrozen_dev plugin<br/>klipper/"]
        upd["OS update service<br/>(stock OS image, not in this repo)"]
        wpa["wpa_supplicant"]
    end
    tjc["TJC touch screen<br/>hmi/ → .tft"]
    fluidd["Fluidd in a browser<br/>fluidd/"]
    cloud["Phrozen cloud<br/>device.phrozen3d.com"]
    mcu["Mainboard MCU · MKS SKIPR STM32F407<br/>Klipper firmware"]
    thr["MKS THR toolhead board"]
    lev["Leveling board · STM32F103<br/>leveling-board/"]
    ams["AMS multi-color unit<br/>(optional, not open source)"]

    tjc <-- "UART /dev/ttyS1" --> voron
    voron <-- "WebSocket JSON-RPC<br/>127.0.0.1:7125" --> moon
    fluidd <-- "HTTP / WebSocket" --> moon
    moon <-- "Unix socket API" --> klip
    ota <-- "TCP 127.0.0.1:8809" --> voron
    voron <-- "Unix socket /tmp/UNIX.domain" --> upd
    voron <-- "ctrl socket" --> wpa
    ota <-- "HTTPS + MQTT" --> cloud
    klip <-- "USB serial 230400" --> mcu
    klip <-- "UART /dev/ttyS0" --> thr
    lev -- "probe signal → PB9" --> mcu
    klip <-- "serial /dev/ttyACM1" --> ams
```

## Components and interfaces

| Component | Talks to | How | Purpose |
| --- | --- | --- | --- |
| `voronFDM` (screen-app) | TJC screen | UART `/dev/ttyS1`, Nextion-style text commands | Draws pages, receives touches |
| `voronFDM` | Moonraker | WebSocket `127.0.0.1:7125`, JSON-RPC (`printer.print.start`, `printer.gcode.script`, `server.history.list`, status subscriptions) | Starts/pauses prints, reads temperatures and progress |
| `voronFDM` | `ota_control` | TCP server on `127.0.0.1:8809`, JSON messages | Update availability, download progress, device binding state |
| `voronFDM` | OS update service | Unix socket `/tmp/UNIX.domain` (three connections), JSON commands 504/507/6001 | Applies `.tft`, AMS and `phrozen_dev.zip` update packages |
| `voronFDM` | wpa_supplicant | `/var/run/wpa_supplicant/wlan0` via libwpa_client | Wi-Fi scan and connect |
| `voronFDM` | GPIO | libgpiod | LEDs, power control |
| `ota_control` | Phrozen cloud | HTTPS (libcurl/OpenSSL), MQTT (Eclipse Paho) | Version check, downloads, device registration |
| Klipper `phrozen_dev` plugin | Klipper | `[phrozen_dev]` section in `printer.cfg` | PRZ G-code commands, print start/end flow, power-loss recovery, filament cutter, AMS control |
| Klipper | Mainboard MCU | USB serial, 230400 baud | Steppers X/Y/Z/Z1, bed heater, fans |
| Klipper | MKS THR toolhead | UART `/dev/ttyS0` | Extruder, hotend heater and thermistor, toolhead fans, X endstop |
| Leveling board | Mainboard MCU | Digital signal on `PB9` (`[probe]` and Z endstop) | Detects nozzle contact for homing and bed mesh |
| Fluidd | Moonraker | HTTP/WebSocket | Web interface, served by nginx on the host |

## Boot sequence

1. systemd starts Klipper and Moonraker.
2. `klipperscreen.service` runs `KlipperScreen-start*.sh` from the plugin, which starts
   `serial-screen/voronFDM` (MKS board) or `serial-screen/voronFDM-arm-prz` (Phrozen board).
3. `voronFDM` initialises its defaults, connects to the OS update service, opens the
   screen UART, starts `ota_control`, then waits for Moonraker.
4. On first boot after an update, `voronFDM` copies files shipped in
   `phrozen_dev/serial-screen/` into place (default `printer.cfg` if none exists,
   `virtual_sdcard.py`, `mcu.py`, `crowsnest.conf`, the Fluidd nginx site).

## Update paths

**USB drive** (see [user-guide.md](user-guide.md)): the screen app scans
`<usb>/phrozen_dev/` and picks files by name:

| File name contains | Updates |
| --- | --- |
| `phrozen_dev.zip` | Klipper plugin, `voronFDM`, `ota_control`, default configs |
| `_H11I11_` (`.tft`) | Touch-screen firmware |
| `_H1I1_` | AMS firmware |
| `_H7I7_` | AMS hub firmware |

The files are handed to the OS update service through `/tmp/UNIX.domain`.

**Online**: `ota_control` asks the Phrozen cloud for newer versions, downloads them to
`/tmp`, and the screen app installs them through the same path. Online updates need
device credentials that are provisioned on each printer (see
[ota/README.md](../ota/README.md)); they are not part of this repository.

## Hardware variants

| Variant | Host board | Home directory | screen-app build |
| --- | --- | --- | --- |
| ARCO300, MKS | MKS RK3328 + STM32F407 (I16) | `/home/mks` | `make BOARD=mks` |
| ARCO300, Phrozen | Phrozen RK3308 + STM32F407 (I31) | `/home/prz` | `make BOARD=prz` |

`MAIN_VERSION` in `screen-app/src/Global.h` selects paths and USB handling for each variant.
