# Top-level Makefile for CH32H417 Dual-Core Demo

SDK_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)

ifeq ($(OS),Windows_NT)
    PYTHON      ?= python
    RM          := powershell -Command "Remove-Item -Force
    OPENOCD     ?= openocd.exe
    OPENOCD_CFG ?= wch-dual-core.cfg
else
    PYTHON      ?= python3
    RM          := rm -f
    _OC_BIN_1   := $(SDK_ROOT)/tools/toolchain/OpenOCD/OpenOCD/bin/openocd
    _OC_BIN_2   := $(SDK_ROOT)/tools/toolchain/openocd/bin/openocd
    ifneq ($(wildcard $(_OC_BIN_1)),)
        OPENOCD     := $(_OC_BIN_1)
        OPENOCD_CFG := $(SDK_ROOT)/tools/toolchain/OpenOCD/OpenOCD/bin/wch-dual-core.cfg
    else ifneq ($(wildcard $(_OC_BIN_2)),)
        OPENOCD     := $(_OC_BIN_2)
        OPENOCD_CFG := $(SDK_ROOT)/tools/toolchain/openocd/bin/wch-dual-core.cfg
    else
        OPENOCD     ?= openocd
        OPENOCD_CFG ?= wch-dual-core.cfg
    endif
endif

MERGE_SCRIPT := ../../tools/merge_dualcore.py

V3F_DIR := V3F
V5F_DIR := V5F

V3F_BIN := $(V3F_DIR)/ch32h417_v3f.bin
V5F_BIN := $(V5F_DIR)/ch32h417_v5f.bin
V3F_ELF := $(V3F_DIR)/ch32h417_v3f.elf
V5F_ELF := $(V5F_DIR)/ch32h417_v5f.elf

MERGED_BIN := merged.bin

.PHONY: all v3f v5f merge flash clean

all: merge

v3f:
	@echo "[BUILD] V3F (Small Core 150MHz)..."
	@$(MAKE) -C $(V3F_DIR)

v5f:
	@echo "[BUILD] V5F (Big Core 400MHz)..."
	@$(MAKE) -C $(V5F_DIR)

merge: v3f v5f
	@echo "[MERGE] Merging dual-core binaries into $(MERGED_BIN)..."
	@$(PYTHON) $(MERGE_SCRIPT) --v3f $(V3F_BIN) --v5f $(V5F_BIN) -o $(MERGED_BIN)
	@echo "[DONE] Dual-core build complete: $(MERGED_BIN)"

flash: all
	@echo "[FLASH] Flashing dual-core via WCH OpenOCD..."
	@$(OPENOCD) -f "$(OPENOCD_CFG)" -c "chip_id CH32H417" -c "init" -c "targets wch_riscv.cpu.0" -c "halt" -c "program $(V3F_ELF) verify" -c "program $(V5F_ELF) verify" -c "reset run" -c "shutdown"

clean:
	@$(MAKE) -C $(V3F_DIR) clean
	@$(MAKE) -C $(V5F_DIR) clean
ifeq ($(OS),Windows_NT)
	@$(RM) '$(MERGED_BIN)' -ErrorAction SilentlyContinue
else
	@$(RM) $(MERGED_BIN)
endif
