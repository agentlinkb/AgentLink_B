SDK_ROOT     := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
RISCV_PREFER := gcc15
include $(SDK_ROOT)/tools/mk/riscv_toolchain.mk

CFLAGS    := -march=rv32i -mabi=ilp32 -Os -nostartfiles -ffreestanding \
             -I. -Wall -Wno-unused-parameter
LDFLAGS   := -march=rv32i -mabi=ilp32 -T linker.ld -nostartfiles -ffreestanding $(SPECS_FLAGS) -Wl,--gc-sections

OBJS      := startup.o main.o

.PHONY: all clean check

all: firmware.elf firmware.hex firmware.bin check

firmware.elf: $(OBJS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJS)
	$(SIZE) $@

firmware.hex: firmware.elf
	$(OBJCOPY) -O ihex $< $@

firmware.bin: firmware.elf
	$(OBJCOPY) -O binary $< $@

check: firmware.elf
	@if $(OBJDUMP) -d firmware.elf | grep -qE '\b(csr|mret|sret|ecall|ebreak|mul|div|rem)\b'; then \
		echo "ERROR: Unsupported CSR/M-ext instruction found in firmware.elf!"; \
		exit 1; \
	else \
		echo "[OK] RV32I instruction check passed (0 CSR/M-ext instructions)"; \
	fi

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

%.o: %.S
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) firmware.elf firmware.hex firmware.bin
