# CH32H417 V5F (Big Core) Makefile - MA-74 with UART6 & SymbIO LOG & LWIP
PROJECT_NAME := ch32h417_v5f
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
LINKER_SCRIPT := ./Ld/Link_v5f.ld

LWIP_DIR   := ../../../middleware/lwip
LWIP_SRC   := $(LWIP_DIR)/src
LWIP_CORE  := $(LWIP_SRC)/core
LWIP_IPV4  := $(LWIP_CORE)/ipv4
LWIP_NETIF := $(LWIP_SRC)/netif
LWIP_ETH   := $(LWIP_DIR)/eth
LWIP_PORTS := $(LWIP_DIR)/ports

OBJDIR := obj

OBJS := $(OBJDIR)/main.o \
        $(OBJDIR)/net_lwip.o \
        $(OBJDIR)/symbio_ring.o \
        $(OBJDIR)/system_ch32h417.o \
        $(OBJDIR)/ch32h417_it.o \
        $(OBJDIR)/ch32h417_rcc.o \
        $(OBJDIR)/ch32h417_gpio.o \
        $(OBJDIR)/ch32h417_usart.o \
        $(OBJDIR)/ch32h417_pwr.o \
        $(OBJDIR)/ch32h417_eth.o \
        $(OBJDIR)/core_riscv.o \
        $(OBJDIR)/debug.o \
        $(OBJDIR)/startup_ch32h417_v5f.o \
        $(OBJDIR)/eth_driver_100M.o \
        $(OBJDIR)/ethernetif.o \
        $(OBJDIR)/sys_arch.o \
        $(OBJDIR)/init.o \
        $(OBJDIR)/def.o \
        $(OBJDIR)/mem.o \
        $(OBJDIR)/memp.o \
        $(OBJDIR)/pbuf.o \
        $(OBJDIR)/netif.o \
        $(OBJDIR)/ip.o \
        $(OBJDIR)/timeouts.o \
        $(OBJDIR)/inet_chksum.o \
        $(OBJDIR)/tcp.o \
        $(OBJDIR)/tcp_in.o \
        $(OBJDIR)/tcp_out.o \
        $(OBJDIR)/udp.o \
        $(OBJDIR)/raw.o \
        $(OBJDIR)/etharp.o \
        $(OBJDIR)/ip4.o \
        $(OBJDIR)/ip4_addr.o \
        $(OBJDIR)/ip4_frag.o \
        $(OBJDIR)/icmp.o \
        $(OBJDIR)/dhcp.o \
        $(OBJDIR)/ethernet.o

INCLUDES := -I./User \
            -I../Common \
            -I$(SDK_CORE) \
            -I$(SDK_PERI_INC) \
            -I$(SDK_DEBUG) \
            -I$(LWIP_DIR)/include \
            -I$(LWIP_DIR)/ports \
            -I$(LWIP_SRC)/include \
            -I$(LWIP_ETH)

CFLAGS := -march=rv32imac -mabi=ilp32 -msmall-data-limit=0 -mno-save-restore
CFLAGS += -fmax-errors=20 -Os -fmessage-length=0 -fsigned-char
CFLAGS += -ffunction-sections -fdata-sections -g -DCore_V5F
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

$(OBJDIR)/main.o: User/main.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/net_lwip.o: User/net_lwip.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/symbio_ring.o: ../Common/symbio_ring.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/system_ch32h417.o: User/system_ch32h417.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_it.o: User/ch32h417_it.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_rcc.o: $(SDK_PERI_SRC)/ch32h417_rcc.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_gpio.o: $(SDK_PERI_SRC)/ch32h417_gpio.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_usart.o: $(SDK_PERI_SRC)/ch32h417_usart.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_pwr.o: $(SDK_PERI_SRC)/ch32h417_pwr.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ch32h417_eth.o: $(SDK_PERI_SRC)/ch32h417_eth.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/core_riscv.o: $(SDK_CORE)/core_riscv.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/debug.o: $(SDK_DEBUG)/debug.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/startup_ch32h417_v5f.o: Startup/startup_ch32h417_v5f.S | $(OBJDIR)
	@$(AS) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(OBJDIR)/%.o: $(LWIP_CORE)/%.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: $(LWIP_IPV4)/%.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: $(LWIP_NETIF)/%.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: $(LWIP_ETH)/%.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: $(LWIP_PORTS)/%.c | $(OBJDIR)
	@$(CC) $(CFLAGS) -c -o $@ $<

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
