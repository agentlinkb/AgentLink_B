# CH32H417 USBSS(USB3.0) HOST 读 U 盘 —— 双核镜像构建
#   V3F: 引导桩 (0x00000000) 唤醒 V5F
#   V5F: USBSS HOST + MSC + FAT (0x00010000)

ifeq ($(OS),Windows_NT)
    PYTHON  ?= C:/Users/jason/AppData/Local/Programs/Python/Python313-32/python.exe
    RM      := powershell -Command "Remove-Item -Force
else
    PYTHON  ?= python3
    RM      := rm -f
endif

MERGE_SCRIPT := ../../tools/merge_dualcore.py

V3F_ELF := V3F/ch32h417_v3f.elf
V5F_ELF := V5F/ch32h417_usbss_udisk_v5f.elf
V3F_BIN := V3F/ch32h417_v3f.bin
V5F_BIN := V5F/ch32h417_usbss_udisk_v5f.bin
MERGED  := merged.bin

.PHONY: all v3f v5f merge clean

all: merge

v3f:
	@echo "[BUILD] V3F boot stub ..."
	@$(MAKE) -C V3F

v5f:
	@echo "[BUILD] V5F USBSS HOST app ..."
	@$(MAKE) -C V5F

merge: v3f v5f
	@echo "[MERGE] $(MERGED)"
	@$(PYTHON) $(MERGE_SCRIPT) --v3f $(V3F_BIN) --v5f $(V5F_BIN) -o $(MERGED)
	@echo "[DONE] V3F=$(V3F_ELF)  V5F=$(V5F_ELF)"

clean:
	@$(MAKE) -C V3F clean
	@$(MAKE) -C V5F clean
ifeq ($(OS),Windows_NT)
	@$(RM) '$(MERGED)' -ErrorAction SilentlyContinue
else
	@$(RM) $(MERGED)
endif
