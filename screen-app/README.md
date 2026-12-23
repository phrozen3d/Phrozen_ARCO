# screen-app (voronFDM)

Backend of the ARCO touch screen. A multi-threaded C program that bridges the TJC
touch screen (UART `/dev/ttyS1`) and Klipper (Moonraker WebSocket `127.0.0.1:7125`),
and manages Wi-Fi, USB drives, print history, power-loss recovery and updates.

**Source version: V1.9.7** (`FW_VERSION 25097` in `src/Global.h`), the version this
repository is based on. The later official V1.9.8/V1.9.9 changes are not in this tree. See [docs/verification.md](../docs/verification.md).

| File | Thread / role |
| --- | --- |
| `main.c` | Start-up, defaults, first-boot file installation, starts `ota_control` |
| `Uart_pthread.c` | Screen protocol: parses touches, sends page updates |
| `Websocket_pthread.c`, `Webreceive_pthread.c`, `ws_com.c` | Moonraker JSON-RPC client and status parsing |
| `UDSClient.c` | Unix socket client for the OS update service (`/tmp/UNIX.domain`) |
| `TcpServer_pthread.c` | TCP server on `127.0.0.1:8809` used by `ota_control` |
| `WifiManage_pthread.c`, `TimeFind_pthread.c` | Wi-Fi scan/connect, periodic refresh, idle handling |
| `Usb_pthread.c`, `usb/` | USB drive detection and file lists (`usb/` only for `BOARD=prz`) |
| `Picture_pthread.c`, `Popup_pthread.c` | Thumbnails, pop-up dialogs |
| `prz_reprint.c` | Power-loss recovery |
| `log_states.c`, `Time_pthread.c` | Logging, state persistence, timers |
| `utils.c`, `cJSON.c` | Helpers, JSON parser (cJSON, MIT) |
| `cfg_archive.c` | Configuration history: keeps earlier versions of the `*.cfg` files, saved at start-up, on change and before an update replaces them |
| `diag_export.c` | **Error Log** button: copies logs, configuration and version records to `<usb>/phrozen_diag_<time>/` for support |

Build: `make BOARD=mks` or `make BOARD=prz` (see [docs/building.md](../docs/building.md)).
