# config

Klipper configuration of the ARCO from the official **V1.9.7** firmware (`printer.cfg` version
V25271; the same files ship with V1.9.9).

| File | Content |
| --- | --- |
| `printer.cfg` | Kinematics, steppers, heaters, fans, probe, bed mesh, `[phrozen_dev]` |
| `printer_MCU.cfg` | MCU connections. Replace `<YOUR-MCU-ID>` with the id from `ls /dev/serial/by-id/` |
| `printer_gcode_macro.cfg` | G-code macros |
| `klipper-mcu-skipr.config` | `make menuconfig` settings for the mainboard MCU (MKS SKIPR, STM32F407) |
