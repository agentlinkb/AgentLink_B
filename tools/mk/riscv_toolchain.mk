# AgentLink_B Shared RISC-V GCC Toolchain Auto-Detection & Fallback
#
# Usage in sub-project Makefile:
#   RISCV_PREFER ?= gcc12        # gcc12 (CH32H417 default) or gcc15 (PicoRV32 default)
#   include ../../../tools/mk/riscv_toolchain.mk
#
# User overrides (via env or make arguments):
#   make RISCV_TOOLCHAIN=/path/to/toolchain/bin
#   make RISCV_PREFIX=riscv32-wch-elf-
#
# Exports: CC, AS, LD, OBJCOPY, OBJDUMP, SIZE, SPECS_FLAGS, RISCV_DETECTED

SDK_ROOT ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
RISCV_PREFER ?= gcc12
RISCV_DETECTED :=

ifeq ($(OS),Windows_NT)
    ifeq ($(RISCV_PREFER),gcc15)
        _WIN_CAND_1 := $(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC15/bin
        _WIN_TRIPLE_1 := riscv32-wch-elf-
        _WIN_CAND_2 := $(SDK_ROOT)/tools/toolchain/riscv-wch-gcc12/bin
        _WIN_TRIPLE_2 := riscv-wch-elf-
        _WIN_CAND_3 := $(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC12/bin
        _WIN_TRIPLE_3 := riscv-wch-elf-
    else
        _WIN_CAND_1 := $(SDK_ROOT)/tools/toolchain/riscv-wch-gcc12/bin
        _WIN_TRIPLE_1 := riscv-wch-elf-
        _WIN_CAND_2 := $(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC12/bin
        _WIN_TRIPLE_2 := riscv-wch-elf-
        _WIN_CAND_3 := $(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC15/bin
        _WIN_TRIPLE_3 := riscv32-wch-elf-
    endif

    ifneq ($(RISCV_PREFIX),)
        CC      := $(RISCV_PREFIX)gcc
        AS      := $(CC)
        LD      := $(CC)
        OBJCOPY := $(RISCV_PREFIX)objcopy
        OBJDUMP := $(RISCV_PREFIX)objdump
        SIZE    := $(RISCV_PREFIX)size
        SPECS_FLAGS ?= --specs=nano.specs --specs=nosys.specs
        RISCV_DETECTED := $(RISCV_PREFIX)gcc
    else ifneq ($(RISCV_TOOLCHAIN),)
        export PATH := $(RISCV_TOOLCHAIN);$(PATH)
        _WIN_TRIPLE := $(if $(wildcard $(RISCV_TOOLCHAIN)/riscv32-wch-elf-gcc.exe),riscv32-wch-elf-,riscv-wch-elf-)
        CC      := $(_WIN_TRIPLE)gcc
        AS      := $(CC)
        LD      := $(CC)
        OBJCOPY := $(_WIN_TRIPLE)objcopy
        OBJDUMP := $(_WIN_TRIPLE)objdump
        SIZE    := $(_WIN_TRIPLE)size
        SPECS_FLAGS ?= --specs=nano.specs --specs=nosys.specs
        RISCV_DETECTED := $(RISCV_TOOLCHAIN)/$(_WIN_TRIPLE)gcc
    else
        ifneq ($(shell if exist "$(_WIN_CAND_1)\$(_WIN_TRIPLE_1)gcc.exe" echo 1),)
            RISCV_TOOLCHAIN := $(_WIN_CAND_1)
            _WIN_TRIPLE := $(_WIN_TRIPLE_1)
        else ifneq ($(shell if exist "$(_WIN_CAND_2)\$(_WIN_TRIPLE_2)gcc.exe" echo 1),)
            RISCV_TOOLCHAIN := $(_WIN_CAND_2)
            _WIN_TRIPLE := $(_WIN_TRIPLE_2)
        else ifneq ($(shell if exist "$(_WIN_CAND_3)\$(_WIN_TRIPLE_3)gcc.exe" echo 1),)
            RISCV_TOOLCHAIN := $(_WIN_CAND_3)
            _WIN_TRIPLE := $(_WIN_TRIPLE_3)
        else
            _WIN_TRIPLE := $(_WIN_TRIPLE_1)
        endif
        ifneq ($(RISCV_TOOLCHAIN),)
            export PATH := $(RISCV_TOOLCHAIN);$(PATH)
        endif
        CC      := $(_WIN_TRIPLE)gcc
        AS      := $(CC)
        LD      := $(CC)
        OBJCOPY := $(_WIN_TRIPLE)objcopy
        OBJDUMP := $(_WIN_TRIPLE)objdump
        SIZE    := $(_WIN_TRIPLE)size
        SPECS_FLAGS ?= --specs=nano.specs --specs=nosys.specs
        RISCV_DETECTED := $(_WIN_TRIPLE)gcc
    endif
else
    # Linux / WSL / macOS: use POSIX sh so spaces in "RISC-V Embedded GCC12" never break Make word-splitting
    _RISCV_FIND_DIR_AND_TRIPLE = \
        found_dir=""; found_triple=""; \
        check_local() { \
            if [ -x "$$1/$${2}gcc" ]; then found_dir="$$1"; found_triple="$$2"; return 0; fi; \
            return 1; \
        }; \
        check_path() { \
            if command -v "$${1}gcc" >/dev/null 2>&1; then found_dir=""; found_triple="$$1"; return 0; fi; \
            return 1; \
        }; \
        if [ -n "$(RISCV_TOOLCHAIN)" ]; then \
            for t in riscv-wch-elf- riscv32-wch-elf- riscv64-unknown-elf- riscv32-unknown-elf- riscv-none-elf- riscv-none-embed-; do \
                check_local "$(RISCV_TOOLCHAIN)" "$$t" && break; \
            done; \
        elif [ "$(RISCV_PREFER)" = "gcc15" ]; then \
            check_local "$(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC15/bin" "riscv32-wch-elf-" || \
            check_local "$(SDK_ROOT)/tools/toolchain/riscv-wch-gcc15/bin" "riscv32-wch-elf-" || \
            check_local "$(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC12/bin" "riscv-wch-elf-" || \
            check_local "$(SDK_ROOT)/tools/toolchain/riscv-wch-gcc12/bin" "riscv-wch-elf-" || \
            check_local "$(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC/bin" "riscv-none-embed-" || \
            check_path "riscv32-wch-elf-" || \
            check_path "riscv-wch-elf-" || \
            check_path "riscv64-unknown-elf-" || \
            check_path "riscv32-unknown-elf-" || \
            check_path "riscv-none-elf-" || \
            check_path "riscv-none-embed-" || true; \
        else \
            check_local "$(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC12/bin" "riscv-wch-elf-" || \
            check_local "$(SDK_ROOT)/tools/toolchain/riscv-wch-gcc12/bin" "riscv-wch-elf-" || \
            check_local "$(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC15/bin" "riscv32-wch-elf-" || \
            check_local "$(SDK_ROOT)/tools/toolchain/riscv-wch-gcc15/bin" "riscv32-wch-elf-" || \
            check_local "$(SDK_ROOT)/tools/toolchain/Toolchain/RISC-V Embedded GCC/bin" "riscv-none-embed-" || \
            check_path "riscv-wch-elf-" || \
            check_path "riscv32-wch-elf-" || \
            check_path "riscv64-unknown-elf-" || \
            check_path "riscv32-unknown-elf-" || \
            check_path "riscv-none-elf-" || \
            check_path "riscv-none-embed-" || true; \
        fi

    ifneq ($(RISCV_PREFIX),)
        CC      := $(RISCV_PREFIX)gcc
        AS      := $(CC)
        LD      := $(CC)
        OBJCOPY := $(RISCV_PREFIX)objcopy
        OBJDUMP := $(RISCV_PREFIX)objdump
        SIZE    := $(RISCV_PREFIX)size
        _RISCV_TRIPLE := $(RISCV_PREFIX)
        RISCV_DETECTED := $(RISCV_PREFIX)gcc
    else
        _RISCV_TRIPLE  := $(shell $(_RISCV_FIND_DIR_AND_TRIPLE); printf '%s' "$$found_triple")
        _RISCV_BIN_DIR := $(shell $(_RISCV_FIND_DIR_AND_TRIPLE); printf '%s' "$$found_dir")

        ifneq ($(_RISCV_TRIPLE),)
            ifneq ($(_RISCV_BIN_DIR),)
                CC      := "$(_RISCV_BIN_DIR)/$(_RISCV_TRIPLE)gcc"
                AS      := $(CC)
                LD      := $(CC)
                OBJCOPY := "$(_RISCV_BIN_DIR)/$(_RISCV_TRIPLE)objcopy"
                OBJDUMP := "$(_RISCV_BIN_DIR)/$(_RISCV_TRIPLE)objdump"
                SIZE    := "$(_RISCV_BIN_DIR)/$(_RISCV_TRIPLE)size"
                RISCV_DETECTED := $(_RISCV_BIN_DIR)/$(_RISCV_TRIPLE)gcc
            else
                CC      := $(_RISCV_TRIPLE)gcc
                AS      := $(CC)
                LD      := $(CC)
                OBJCOPY := $(_RISCV_TRIPLE)objcopy
                OBJDUMP := $(_RISCV_TRIPLE)objdump
                SIZE    := $(_RISCV_TRIPLE)size
                RISCV_DETECTED := $(_RISCV_TRIPLE)gcc
            endif
        endif
    endif

    # Determine appropriate libc specs flags for the detected compiler
    ifndef SPECS_FLAGS
        ifneq ($(RISCV_DETECTED),)
            SPECS_FLAGS := $(shell \
                if $(CC) -march=rv32imac -mabi=ilp32 --specs=nano.specs --specs=nosys.specs -x c -E /dev/null >/dev/null 2>&1; then \
                    printf '%s' '--specs=nano.specs --specs=nosys.specs'; \
                elif $(CC) -march=rv32imac -mabi=ilp32 --specs=picolibc.specs -x c -E /dev/null >/dev/null 2>&1; then \
                    printf '%s' '--specs=picolibc.specs'; \
                fi)
        endif
    endif

    ifneq ($(MAKECMDGOALS),clean)
        ifeq ($(RISCV_DETECTED),)
            $(error No RISC-V GCC toolchain found! Run "$(SDK_ROOT)/setup_env.sh" for setup guidance, extract WCH MRS_Toolchain_Linux_X64_*.tar.xz into "$(SDK_ROOT)/tools/toolchain/", install system fallback via "sudo apt-get install -y gcc-riscv64-unknown-elf picolibc-riscv64-unknown-elf", or pass RISCV_TOOLCHAIN=/path/to/bin)
        endif
    endif
endif
