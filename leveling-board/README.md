# leveling-board

Firmware of the ARCO leveling board (STM32F103CB, 8 MHz crystal). It reads the
piezo sensors through the ADCs and signals nozzle contact to the mainboard, which
Klipper uses as `[probe]` and Z endstop on pin `PB9`.

| Path | Content |
| --- | --- |
| `Core/` | STM32CubeMX-generated init code and `main.c` |
| `USER/SCAN.C`, `USER/USER.C` | Sensor scanning and contact detection |
| `USER/SEGGER_RTT*` | SEGGER RTT debug output |
| `Drivers/` | ST HAL and CMSIS |
| `Middlewares/ST/ARM/DSP/Inc` | CMSIS-DSP headers (types only) |
| `gcc/` | GCC linker script |
| `MDK-ARM/` | Original Keil MDK project |

Changes made so the code also builds with GCC (behaviour unchanged): Keil-only
`__asm` function and `stdint` typedefs guarded with `#if defined(__CC_ARM)`, array
initialiser `= {0}`, include file name case, unused `arm_const_structs.h` include
removed.

Build: `make` → `build/arco-leveling.hex` (see [docs/building.md](../docs/building.md#leveling-board)).
