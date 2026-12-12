# CH32H417 V3F (Small Core) Makefile
PROJECT_NAME := ch32h417_usbss_udisk_v3u
TARGET       := $(PROJECT_NAME).elf
HEX_FILE     := $(PROJECT_NAME).hex
BIN_FILE     := $(PROJECT_NAME).bin

ifeq ($(OS),Windows_NT)
    INTERNAL_RISCV := $(abspath ../../../tools/toolchain/riscv-wch-gcc12/bin)
    ifneq ($(wildcard $(INTERNAL_RISCV)/riscv-wch-elf-gcc.exe),)
        RISCV_TOOLCHAIN ?= $(INTERNAL_RISCV)
    else
        TOOLCHAIN_BASE  ?= D:/code/netlink/tool/MounRiverStudio/MounRiver_Studio2/resources/app/resources/win32/components/WCH/Toolchain
        RISCV_TOOLCHAIN ?= $(TOOLCHAIN_BASE)/RISC-V Embedded GCC12/bin
    endif
    export PATH := $(RISCV_TOOLCHAIN):$(PATH)
    CC      := riscv-wch-elf-gcc
    AS      := $(CC)
    OBJCOPY := riscv-wch-elf-objcopy
    SIZE    := riscv-wch-elf-size
    SPECS_FLAGS := --specs=nano.specs --specs=nosys.specs
    MKDIR   := powershell -Command "New-Item -ItemType Directory -Force -Path
    RM      := powershell -Command "Remove-Item -Recurse -Force
else
    # Linux / WSL
    INTERNAL_RISCV := $(abspath ../../../tools/toolchain/riscv-wch-gcc12/bin)
    ifneq ($(wildcard $(INTERNAL_RISCV)/riscv-wch-elf-gcc),)
        export PATH := $(INTERNAL_RISCV):$(PATH)
        CC      := $(INTERNAL_RISCV)/riscv-wch-elf-gcc
        AS      := $(CC)
        OBJCOPY := $(INTERNAL_RISCV)/riscv-wch-elf-objcopy
        SIZE    := $(INTERNAL_RISCV)/riscv-wch-elf-size
        SPECS_FLAGS := --specs=nano.specs --specs=nosys.specs
    else ifneq ($(shell which riscv-wch-elf-gcc 2>/dev/null),)
        CC      := riscv-wch-elf-gcc
        AS      := $(CC)
        OBJCOPY := riscv-wch-elf-objcopy
        SIZE    := riscv-wch-elf-size
        SPECS_FLAGS := --specs=nano.specs --specs=nosys.specs
    else ifneq ($(shell which riscv64-unknown-elf-gcc 2>/dev/null),)
        CC      := riscv64-unknown-elf-gcc
        AS      := $(CC)
        OBJCOPY := riscv64-unknown-elf-objcopy
        SIZE    := riscv64-unknown-elf-size
        SPECS_FLAGS := --specs=picolibc.specs
    endif
    MKDIR   := mkdir -p
    RM      := rm -rf
endif

SDK_PATH      := ../../../bsp/wch
SDK_CORE      := $(SDK_PATH)/Core
SDK_PERI_INC  := $(SDK_PATH)/drivers/inc
SDK_PERI_SRC  := $(SDK_PATH)/drivers/src
SDK_DEBUG     := $(SDK_PATH)/Debug
LINKER_SCRIPT := ./Ld/Link_v3u.ld

OBJDIR := obj

OBJS := $(OBJDIR)/main.o \
        $(OBJDIR)/ss_udisk.o \
        $(OBJDIR)/ch32h417_enum.o \
        $(OBJDIR)/ch32h417_udisk.o \
        $(OBJDIR)/ch32h417_usbss_host.o \
        $(OBJDIR)/ch32h417_usbhs_host.o \
        $(OBJDIR)/system_ch32h417.o \
        $(OBJDIR)/ch32h417_it.o \
        $(OBJDIR)/ch32h417_rcc.o \
        $(OBJDIR)/ch32h417_gpio.o \
        $(OBJDIR)/ch32h417_usart.o \
        $(OBJDIR)/ch32h417_tim.o \
        $(OBJDIR)/ch32h417_pwr.o \
        $(OBJDIR)/ch32h417_flash.o \
        $(OBJDIR)/core_riscv.o \
        $(OBJDIR)/debug.o \
        $(OBJDIR)/startup_ch32h417_v3f.o

INCLUDES := -I./User \
            -I../Common \
            -I$(SDK_CORE) \
            -I$(SDK_PERI_INC) \
            -I$(SDK_DEBUG)

CFLAGS := -march=rv32imac -mabi=ilp32 -msmall-data-limit=0 -mno-save-restore
CFLAGS += -fmax-errors=20 -Os -fmessage-length=0 -fsigned-char
CFLAGS += -ffunction-sections -fdata-sections -g -DCore_V3F
CFLAGS += -DSS_MB_ADDR=0x20118000U
CFLAGS += $(INCLUDES) $(SPECS_FLAGS) -std=gnu99

LDFLAGS := $(CFLAGS) -T $(LINKER_SCRIPT) -nostartfiles -Xlinker --gc-sections
LDFLAGS += -Wl,-Map=$(OBJDIR)/$(PROJECT_NAME).map

all: $(TARGET) $(BIN_FILE) $(HEX_FILE)
	@$(SIZE) --format=berkeley "$(TARGET)"

ifeq ($(OS),Windows_NT)
$(OBJDIR):
	@$(MKDIR) '$(OBJDIR)' | Out-Null
else
$(OBJDIR):
	@$(MKDIR) $(OBJDIR)
endif

$(OBJDIR)/ss_udisk.o: ../Common/ss_udisk.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_enum.o: ../Common/ch32h417_enum.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_udisk.o: ../Common/ch32h417_udisk.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_usbss_host.o: ../Common/ch32h417_usbss_host.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_usbhs_host.o: ../Common/ch32h417_usbhs_host.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_usart.o: $(SDK_PERI_SRC)/ch32h417_usart.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_tim.o: $(SDK_PERI_SRC)/ch32h417_tim.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_pwr.o: $(SDK_PERI_SRC)/ch32h417_pwr.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<
$(OBJDIR)/main.o: User/main.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/system_ch32h417.o: User/system_ch32h417.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_it.o: User/ch32h417_it.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_rcc.o: $(SDK_PERI_SRC)/ch32h417_rcc.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_gpio.o: $(SDK_PERI_SRC)/ch32h417_gpio.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_flash.o: $(SDK_PERI_SRC)/ch32h417_flash.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/core_riscv.o: $(SDK_CORE)/core_riscv.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/debug.o: $(SDK_DEBUG)/debug.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/startup_ch32h417_v3f.o: Startup/startup_ch32h417_v3f.S | $(OBJDIR)
	@$(AS) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(TARGET): $(OBJS)
	@$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BIN_FILE): $(TARGET)
	@$(OBJCOPY) -O binary $< $@

$(HEX_FILE): $(TARGET)
	@$(OBJCOPY) -O ihex $< $@

clean:
ifeq ($(OS),Windows_NT)
	@$(RM) '$(OBJDIR)', '$(TARGET)', '$(BIN_FILE)', '$(HEX_FILE)' -ErrorAction SilentlyContinue
else
	@$(RM) $(OBJDIR) $(TARGET) $(BIN_FILE) $(HEX_FILE)
endif
