# ARCO leveling board firmware (STM32F103CB) - GNU Arm toolchain build.
# The original Keil MDK project is kept in MDK-ARM/ for reference.
#
#   make            # build/arco-leveling.{elf,hex,bin}

PREFIX ?= arm-none-eabi-
CC      = $(PREFIX)gcc
OBJCOPY = $(PREFIX)objcopy
SIZE    = $(PREFIX)size
BUILD  ?= build
TARGET  = arco-leveling

HAL = Drivers/STM32F1xx_HAL_Driver/Src
SRCS = Core/Src/main.c Core/Src/stm32f1xx_hal_msp.c Core/Src/stm32f1xx_it.c \
       Core/Src/system_stm32f1xx.c \
       $(addprefix $(HAL)/stm32f1xx_hal, .c _adc.c _adc_ex.c _cortex.c _dma.c _exti.c \
           _flash.c _flash_ex.c _gpio.c _gpio_ex.c _pwr.c _rcc.c _rcc_ex.c _tim.c _tim_ex.c _uart.c) \
       USER/SCAN.C USER/USER.C USER/SEGGER_RTT.c USER/SEGGER_RTT_printf.c
ASM  = Drivers/CMSIS/Device/ST/STM32F1xx/Source/Templates/gcc/startup_stm32f103xb.s

MCU     = -mcpu=cortex-m3 -mthumb
DEFS    = -DUSE_HAL_DRIVER -DSTM32F103xB
INCS    = -ICore/Inc -IUSER -IDrivers/STM32F1xx_HAL_Driver/Inc \
          -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy \
          -IDrivers/CMSIS/Device/ST/STM32F1xx/Include -IDrivers/CMSIS/Include -IMiddlewares/ST/ARM/DSP/Inc
CFLAGS  = $(MCU) $(DEFS) $(INCS) -Os -g -Wall -ffunction-sections -fdata-sections -x c
LDFLAGS = $(MCU) -specs=nano.specs -specs=nosys.specs -Tgcc/STM32F103XB_FLASH.ld \
          -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map -Wl,--print-memory-usage

OBJS = $(patsubst %,$(BUILD)/%.o,$(SRCS) $(ASM))

all: $(BUILD)/$(TARGET).hex $(BUILD)/$(TARGET).bin

$(BUILD)/$(TARGET).elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD)/%.hex: $(BUILD)/%.elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD)/%.bin: $(BUILD)/%.elf
	$(OBJCOPY) -O binary -S $< $@

$(BUILD)/%.s.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(MCU) -c $< -o $@

$(BUILD)/%.o: %
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
