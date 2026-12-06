##############################################################################
# NanoVNA-A (STM32F072) firmware - bare-metal build
#
# No ChibiOS dependency: CMSIS device headers, the ST USB-FS-Device library
# and the local compact peripheral drivers are used directly.
##############################################################################

TARGET  = NanoVNA_A
DEBUG   = 1
OPT     = -Os
LTO    ?= -flto

BUILD_DIR = build/obj
EXEC_DIR  = build

# GCC needs a writable temp directory (system temp may be sandboxed)
TMP_DIR = $(EXEC_DIR)/tmp
TMP = $(TMP_DIR)
TEMP = $(TMP_DIR)
TMPDIR = $(TMP_DIR)
export TMP TEMP TMPDIR

# Detect whether make is using a POSIX shell or cmd.exe
SHELL_PROBE := $(shell echo $$0)
ifneq ($(findstring sh,$(SHELL_PROBE)),)
  MKDIR_P = mkdir -p $(1)
  RM_RF   = rm -rf $(1)
  DEVNULL = /dev/null
else
  MKDIR_P = mkdir $(subst /,\,$(1))
  RM_RF   = if exist $(subst /,\,$(1)) rmdir /s /q $(subst /,\,$(1))
  DEVNULL = NUL
endif

# project version
ifndef VERSION
VERSION := $(shell git describe --tags 2>$(DEVNULL))
endif
ifeq ($(VERSION),)
VERSION := unknown
endif

#######################################
# target mcu
#######################################
CPU = -mcpu=cortex-m0
MCU = $(CPU) -mthumb -mno-thumb-interwork

LDSCRIPT = STM32F072xB_bare.ld

C_DEFS  = -DSTM32F072
C_DEFS += -DVERSION=\"$(VERSION)\"
C_DEFS += -DVNA_AUTO_SELECT_RTC_SOURCE

# Include paths
C_INCLUDES  = -I.
C_INCLUDES += -IUSB/CMSIS
C_INCLUDES += -IUSB/device
C_INCLUDES += -IUSB/core
C_INCLUDES += -IUSB/cdc
C_INCLUDES += -INANOVNA_STM32_F072

# CMSIS + ST USB-FS-Device library
C_SOURCES  = USB/device/usb_core.c
C_SOURCES += USB/device/usb_dcd.c
C_SOURCES += USB/device/usb_dcd_int.c
C_SOURCES += USB/core/usbd_core.c
C_SOURCES += USB/core/usbd_ioreq.c
C_SOURCES += USB/core/usbd_req.c
C_SOURCES += USB/cdc/usbd_cdc_core.c

# USB glue and descriptors
C_SOURCES += usb_bsp.c
C_SOURCES += usbd_desc.c
C_SOURCES += usbd_usr.c
C_SOURCES += usbd_pwr.c
C_SOURCES += usb_cdc.c
C_SOURCES += usb_msc.c

# Board support
C_SOURCES += NANOVNA_STM32_F072/board.c

# Bare-metal BSP, clock, printf
C_SOURCES += system_stm32f0xx.c
C_SOURCES += bsp.c
C_SOURCES += vna_printf.c
C_SOURCES += font.c

# FatFs
C_SOURCES += FatFs/ff.c
C_SOURCES += FatFs/ffunicode.c

# Fonts
C_SOURCES += fonts/numfont16x22.c
C_SOURCES += fonts/Font5x7.c
C_SOURCES += fonts/font12_data.c
C_SOURCES += fonts/font10_data.c
C_SOURCES += fonts/legacy_symbols.c

# Application
C_SOURCES += main.c
C_SOURCES += common.c
C_SOURCES += si5351.c
C_SOURCES += tlv320aic3204.c
C_SOURCES += dsp.c
C_SOURCES += plot.c
C_SOURCES += ui.c
C_SOURCES += lcd.c
C_SOURCES += data_storage.c
C_SOURCES += hardware.c
C_SOURCES += vna_math.c

ASM_SOURCES = startup_stm32f072.s

# Keep the measurement/DSP hot paths at -O2, everything else size optimized
$(BUILD_DIR)/dsp.o: CFLAGS += -O2
$(BUILD_DIR)/vna_math.o: CFLAGS += -O2

LIBS += -lm

#######################################
# toolchain
#######################################
PREFIX ?= arm-none-eabi-

CC   = $(PREFIX)gcc
AS   = $(PREFIX)gcc -x assembler-with-cpp
CP   = $(PREFIX)objcopy
SZ   = $(PREFIX)size
HEX  = $(CP) -O ihex
BIN  = $(CP) -O binary -S

ASFLAGS = $(MCU) $(C_DEFS) $(C_INCLUDES) $(OPT) -Wall

CFLAGS += $(MCU) $(C_DEFS) $(C_INCLUDES) $(OPT) $(LTO) -Wall -Wextra -Wundef -Wno-missing-field-initializers \
          -Wstrict-prototypes -ffunction-sections -fdata-sections -fno-common \
          -fomit-frame-pointer -fstack-usage -ffast-math \
          -fsingle-precision-constant -std=c11 --specs=nano.specs

ifeq ($(DEBUG), 1)
CFLAGS += -ggdb
endif

CFLAGS += -MMD -MP -MF"$(@:%.o=%.d)"

#######################################
# LDFLAGS
#######################################
LDFLAGS = $(MCU) $(OPT) $(LTO) -ggdb -fomit-frame-pointer --specs=nano.specs \
          -std=c11 -ffast-math -fsingle-precision-constant \
          -ffunction-sections -fdata-sections -fno-common \
          -nostartfiles -L$(dir $(LDSCRIPT)) \
          -Wl,-Map=$(EXEC_DIR)/$(TARGET).map,--cref,--no-warn-mismatch \
          -T$(LDSCRIPT) -Wl,--gc-sections \
          -Xlinker --print-memory-usage \
          $(LIBS)

all: $(EXEC_DIR)/$(TARGET).elf $(EXEC_DIR)/$(TARGET).hex $(EXEC_DIR)/$(TARGET).bin

OBJECTS  = $(addprefix $(BUILD_DIR)/,$(notdir $(ASM_SOURCES:.s=.o)))
vpath %.s $(sort $(dir $(ASM_SOURCES)))
OBJECTS += $(addprefix $(BUILD_DIR)/,$(notdir $(C_SOURCES:.c=.o)))
vpath %.c $(sort $(dir $(C_SOURCES)))

$(BUILD_DIR)/%.o: %.c Makefile | $(BUILD_DIR) $(TMP_DIR)
	@echo [CC]    $<
	@$(CC) -c $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: %.s Makefile | $(BUILD_DIR) $(TMP_DIR)
	@echo [AS]    $<
	@$(AS) -c $(ASFLAGS) $< -o $@

$(EXEC_DIR)/$(TARGET).elf: $(OBJECTS) Makefile $(LDSCRIPT) | $(EXEC_DIR)
	@echo [LD]    $@
	@$(CC) $(OBJECTS) $(LDFLAGS) -o $@

$(EXEC_DIR)/%.hex: $(EXEC_DIR)/%.elf | $(EXEC_DIR)
	@echo [HEX]   $< to $@
	@$(HEX) $< $@

$(EXEC_DIR)/%.bin: $(EXEC_DIR)/%.elf | $(EXEC_DIR)
	@echo [BIN]   $< to $@
	@$(BIN) $< $@

$(BUILD_DIR):
	@$(call MKDIR_P,$(BUILD_DIR))

$(EXEC_DIR):
	@$(call MKDIR_P,$(EXEC_DIR))

$(TMP_DIR):
	@$(call MKDIR_P,$(TMP_DIR))

.PHONY: run
run: $(EXEC_DIR)/$(TARGET).bin
	jlink -CommanderScript program.jlink

.PHONY: size
size: $(EXEC_DIR)/$(TARGET).elf
	@$(SZ) $<

.PHONY: clean
clean:
	@$(call RM_RF,$(BUILD_DIR))
	@echo Clean Build Finish

.PHONY: cleanall
cleanall: clean
	@$(call RM_RF,$(EXEC_DIR))
	@echo Clean Exec Finish

-include $(wildcard $(BUILD_DIR)/*.d)

# *** EOF ***
