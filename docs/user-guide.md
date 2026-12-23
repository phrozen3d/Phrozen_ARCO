# ARCO firmware user guide

This guide is for ARCO owners who want to install firmware built from this
repository. It uses the same USB update procedure as the official firmware.

> **Before you start**
> - The printer must run the stock ARCO system (any official firmware). The USB
>   update is applied by a service in that system.
> - Do not unplug the USB drive or switch the printer off during an update.
> - This firmware is equivalent to the official **V1.9.7**. On a printer that runs
>   V1.9.8 or V1.9.9, installing it is a downgrade.
> - To go back to the official firmware, install an official package (V1.9.9 is the
>   latest) the same way.

## 1. Get the update files

Choose one:

- **Download** the `arco-firmware-…` artifact of the latest successful run on the
  [Actions page](https://github.com/phrozen3d/Phrozen_ARCO/actions), or a file from
  [Releases](https://github.com/phrozen3d/Phrozen_ARCO/releases) when one is published.
  Unzip it and use the `usb/phrozen_dev` folder.
- **Build** it yourself (needs Docker, see [building.md](building.md)):

  ```sh
  scripts/build-all.sh
  scripts/package-usb-update.sh
  ```

  The folder is created at `out/usb/phrozen_dev/`.

The folder contains:

| File | Purpose |
| --- | --- |
| `phrozen_dev.zip` | Klipper plugin, screen backend (`voronFDM`), update service (`ota_control`) |
| `printer.cfg`, `printer_MCU.cfg`, `printer_gcode_macro.cfg` | Reference copies of the V1.9.7 configuration (unchanged in V1.9.9). The update does **not** overwrite your configuration. |
| `SHA256SUMS` | Checksums of the files above |

The touch-screen firmware (`FW_Arco-HMI_H11I11_V25098_TJC.tft`) is not built
automatically, because it needs the Windows-only TJC editor. Updating the screen is
only needed on printers older than V1.9.7 (V1.9.7 and V1.9.9 use the same screen version,
V25098); use the `.tft` file from an official V1.9.7 or V1.9.9 package and pass it to the packaging script with
`--hmi <file>`.

## 2. Install from a USB drive

1. Copy the whole `phrozen_dev` folder to the **root** of a USB drive.
2. Plug the drive into the printer. After 3–5 seconds a USB icon appears in the
   top-right corner of the home screen.
3. Open **Settings**, tap **Update**, then tap the update button in the dialog.
   You can also restart the printer and tap **Update** in the dialog that appears.
4. Wait 3–5 minutes for the update to finish, then restart the printer.
5. After the restart, open **Settings → Calibration** and run **auto-leveling** and
   **resonance compensation** (in either order). The printer is then ready.

## 3. Check the installation

- The printer starts to the home screen and shows the bed and nozzle temperatures.
- The firmware version reads `1.9.7-oss`.
- Fluidd opens at `http://<printer-ip>/` in a browser on the same network.
- A short test print works. The printer ships with `FDM_TEST.gcode` for this.

If the screen stays on the boot logo or shows a connection error, reinstall the
official firmware package from a USB drive and report the problem in
[Issues](https://github.com/phrozen3d/Phrozen_ARCO/issues) with `klippy.log`
(Fluidd → Configuration → logs).

## 4. Online updates

Online updates through the touch screen use Phrozen's update server and need
device credentials. The official firmware has them built in; firmware built from
this repository reads them from files on the printer instead (see
[ota/README.md](../ota/README.md)), and stock printers do not have those files.
**After installing firmware from this repository, online updates are therefore
disabled**; printing and USB updates work normally. Use USB updates, or reinstall the
official firmware to get online updates back.

## 5. Advanced: configuration and MCU firmware

- **Printer configuration** lives in `printer_data/config/` on the printer and can be
  edited in Fluidd. `printer_MCU.cfg` contains the USB id of your mainboard; keep your
  own copy, the one in this repository has a placeholder.
- **Mainboard MCU (Klipper)**: only needed if Klipper reports an MCU version mismatch.
  Build `out/klipper-skipr.bin` (see [building.md](building.md#mainboard-mcu)) and
  flash it as described there.
- **Leveling board**: normally never needs an update. Flashing requires an ST-Link or
  J-Link programmer and opening the printer; see [building.md](building.md#leveling-board).

## 6. Collect diagnostics for support

When you contact Phrozen support or open an issue, attach a diagnostics export:

1. Insert a USB drive with free space.
2. On the touch screen, tap **Error Log**. Wait for the message
   "Error log has been exported to the USB."
3. The drive now holds `klippy.log` and a folder `phrozen_diag_<date>-<time>/` with
   the printer's logs, its configuration files (`*.cfg`, including earlier
   versions the printer keeps) and firmware version information. `manifest.txt` in the folder lists every file.

The export contains no Wi-Fi settings and no device credentials, and nothing is sent
over the network. Check the files before you post them publicly.

Support usually asks you to reinstall the official firmware first and see whether the
problem remains. A problem that goes away on the official firmware is fixed by the
reinstall itself.
