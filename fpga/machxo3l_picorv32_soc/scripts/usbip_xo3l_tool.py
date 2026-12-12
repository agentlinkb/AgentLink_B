#!/usr/bin/env python3
"""
Path A (zero-sudo) user-space USB/IP tool for MachXO3L-6900C Starter Kit (FT2232H 1-1.3).
Supports:
  - Hardware JTAG-to-SPI transparent bridge (LSC_PROG_SPI 0x3A) for direct external SPI Flash U6 access
    (requires FEABITS MSPI=1, e.g. 0x1820; supports --fw-only @0x040000, --bit-only, full, or custom offset)
  - LSC_REFRESH (0x79) cold-boot from external SPI Flash U6 with DONE/BUSY polling
  - Official SVF playback to VOLATILE SRAM (NEVER touches NVCM or Feature Row!)
  - FT2232H Channel B UART (115200 8N1) communication
  - Legacy SRAM uart_spi_bridge fallback (probe-u6 / flash-u6)
"""
import argparse
import hashlib
import re
import socket
import struct
import sys
import time

BITREV = bytes(int(f"{i:08b}"[::-1], 2) for i in range(256))
EXPECTED_IDCODE = 0x412BD043
FORBIDDEN_NONVOLATILE_IRS = {0x70, 0xE4, 0xF8, 0xCE, 0xCF, 0xF1}


def recvall(s, n):
    buf = bytearray()
    while len(buf) < n:
        c = s.recv(n - len(buf))
        if not c:
            raise EOFError(f"EOF at {len(buf)}/{n}")
        buf.extend(c)
    return bytes(buf)


class UsbIpFtdi2232:
    def __init__(self, host="127.0.0.1", port=13240, busid="1-1.3", timeout=20.0):
        self.s = socket.create_connection((host, port), timeout=timeout)
        self.s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        req = struct.pack(">HHI32s", 0x0111, 0x8003, 0, busid.encode())
        self.s.sendall(req)
        hdr = recvall(self.s, 8)
        ver, code, status = struct.unpack(">HHI", hdr)
        if status != 0:
            raise RuntimeError(f"OP_REP_IMPORT failed: ver=0x{ver:x} code=0x{code:x} status={status}")
        dev = recvall(self.s, 312)
        busnum, devnum = struct.unpack(">II", dev[288:296])
        self.devid = (busnum << 16) | devnum
        self.seq = 0

    def _submit(self, direction, ep, data=b"", setup=b"\x00" * 8, in_len=0):
        self.seq += 1
        tlen = in_len if direction == 1 else len(data)
        hdr = struct.pack(
            ">IIIIIIIIII8s",
            1, self.seq, self.devid, direction, ep,
            0, tlen, 0, 0, 0, setup,
        )
        self.s.sendall(hdr + (b"" if direction == 1 else data))
        rhdr = recvall(self.s, 48)
        _, _, _, _, _, status, actual, _, _, _ = struct.unpack(">IIIIIiIIII", rhdr[:40])
        rdata = recvall(self.s, actual) if (direction == 1 and actual > 0) else b""
        if status != 0:
            raise RuntimeError(f"URB error ep={ep} dir={direction} status={status}")
        return rdata

    def ctrl_out(self, reqtype, req, val, idx):
        setup = struct.pack("<BBHHH", reqtype, req, val, idx, 0)
        return self._submit(0, 0, b"", setup=setup)

    # Channel A (JTAG MPSSE): index=1, IN=EP1, OUT=EP2
    def bulk_out_a(self, data):
        for off in range(0, len(data), 4096):
            self._submit(0, 2, data[off:off + 4096])

    def bulk_in_a(self, max_len=512):
        raw = self._submit(1, 1, in_len=max_len)
        return raw[2:] if len(raw) >= 2 else b""

    def read_exact_a(self, n):
        out = bytearray()
        for _ in range(200):
            if len(out) >= n:
                break
            out.extend(self.bulk_in_a(512))
            if len(out) < n:
                time.sleep(0.003)
        if len(out) < n:
            raise TimeoutError(f"ChA short read {len(out)}/{n}: {out.hex()}")
        return bytes(out[:n])

    # Channel B (UART): index=2, IN=EP3, OUT=EP4
    def init_uart_b(self, baud=115200):
        self.ctrl_out(0x40, 0x00, 0, 2)       # Reset SIO
        self.ctrl_out(0x40, 0x0B, 0x0000, 2)  # UART mode
        self.ctrl_out(0x40, 0x04, 0x0008, 2)  # 8N1
        div = round(3000000 / baud)
        self.ctrl_out(0x40, 0x03, div, 2)     # SetBaudRate
        self.ctrl_out(0x40, 0x09, 2, 2)       # Latency 2ms
        self.ctrl_out(0x40, 0x00, 1, 2)       # Purge RX
        self.ctrl_out(0x40, 0x00, 2, 2)       # Purge TX
        for _ in range(3):
            if not self.uart_b_read_once():
                break

    def uart_b_write(self, data):
        for off in range(0, len(data), 512):
            self._submit(0, 4, data[off:off + 512])

    def uart_b_read_once(self, max_len=512):
        raw = self._submit(1, 3, in_len=max_len)
        return raw[2:] if len(raw) >= 2 else b""

    def uart_b_read_exact(self, n, timeout_s=3.0):
        out = bytearray()
        deadline = time.time() + timeout_s
        while len(out) < n and time.time() < deadline:
            d = self.uart_b_read_once(512)
            if d:
                out.extend(d)
            else:
                time.sleep(0.003)
        if len(out) < n:
            raise TimeoutError(f"UART ChB short read {len(out)}/{n}: {out.hex()}")
        return bytes(out[:n])

    def uart_b_read_for(self, dur_s=1.0):
        out = bytearray()
        deadline = time.time() + dur_s
        while time.time() < deadline:
            d = self.uart_b_read_once(512)
            if d:
                out.extend(d)
            else:
                time.sleep(0.02)
        return bytes(out)

    # JTAG MPSSE primitives on Channel A
    def init_jtag_a(self, tck_mhz=3.0):
        self.ctrl_out(0x40, 0x00, 0, 1)
        self.ctrl_out(0x40, 0x00, 1, 1)
        self.ctrl_out(0x40, 0x00, 2, 1)
        self.ctrl_out(0x40, 0x09, 2, 1)
        self.ctrl_out(0x40, 0x0B, 0x0000, 1)
        time.sleep(0.015)
        self.ctrl_out(0x40, 0x0B, 0x0200, 1)
        time.sleep(0.015)
        div = max(1, int(round(6.0 / tck_mhz)) - 1)
        self.bulk_out_a(bytes([
            0x8B, 0x97, 0x8D,
            0x86, div & 0xFF, (div >> 8) & 0xFF,
            0x80, 0x08, 0x0B,
            0x85,
        ]))

    def tms(self, bits, tdi=0):
        val = sum((b & 1) << i for i, b in enumerate(bits)) | ((tdi & 1) << 7)
        self.bulk_out_a(bytes([0x4B, len(bits) - 1, val]))

    def runtest(self, n_tck=2, delay_s=0.0):
        while n_tck > 0:
            c = min(7, n_tck)
            self.tms([0] * c)
            n_tck -= c
        if delay_s > 0:
            time.sleep(delay_s)

    def sir(self, ir_byte, read_tdo=False):
        if ir_byte in FORBIDDEN_NONVOLATILE_IRS:
            raise RuntimeError(f"SAFETY ABORT: forbidden non-volatile IR 0x{ir_byte:02X}!")
        if not read_tdo:
            cmd = bytearray([
                0x4B, 3, 0b0011,
                0x1B, 6, ir_byte & 0x7F,
                0x4B, 0, 0x01 | (((ir_byte >> 7) & 1) << 7),
                0x4B, 1, 0b01,
            ])
            self.bulk_out_a(bytes(cmd))
            return 0
        cmd = bytearray([
            0x4B, 3, 0b0011,
            0x3B, 6, ir_byte & 0x7F,
            0x6B, 0, 0x01 | (((ir_byte >> 7) & 1) << 7),
            0x4B, 1, 0b01, 0x87,
        ])
        self.bulk_out_a(bytes(cmd))
        raw = self.read_exact_a(2)
        return ((raw[0] >> 1) & 0x7F) | (((raw[1] >> 7) & 1) << 7)

    def sdr_int(self, nbits, write_val=0):
        n_full = (nbits - 1) // 8
        rem = (nbits - 1) % 8
        cmd = bytearray([0x4B, 2, 0b001])
        expect = 0
        v = write_val
        if n_full > 0:
            cmd.extend([0x39, (n_full - 1) & 0xFF, ((n_full - 1) >> 8) & 0xFF])
            for _ in range(n_full):
                cmd.append(v & 0xFF)
                v >>= 8
            expect += n_full
        if rem > 0:
            cmd.extend([0x3B, rem - 1, v & ((1 << rem) - 1)])
            v >>= rem
            expect += 1
        cmd.extend([0x6B, 0, 0x01 | ((v & 1) << 7)])
        expect += 1
        cmd.extend([0x4B, 1, 0b01, 0x87])
        self.bulk_out_a(bytes(cmd))
        raw = self.read_exact_a(expect)
        out = 0
        pos = 0
        idx = 0
        for _ in range(n_full):
            out |= raw[idx] << pos
            pos += 8
            idx += 1
        if rem > 0:
            out |= (raw[idx] >> (8 - rem)) << pos
            pos += rem
            idx += 1
        out |= ((raw[idx] >> 7) & 1) << pos
        return out

    def sdr_write_lsb_bytes(self, nbits, lsb_bytes):
        """Fast write-only SDR shift of nbits from LSB-first byte array."""
        n_full = (nbits - 1) // 8
        rem = (nbits - 1) % 8
        self.tms([1, 0, 0])  # Idle -> Shift-DR
        chunk_sz = 4096
        for off in range(0, n_full, chunk_sz):
            chunk = lsb_bytes[off:min(n_full, off + chunk_sz)]
            n = len(chunk) - 1
            self.bulk_out_a(bytes([0x19, n & 0xFF, (n >> 8) & 0xFF]) + chunk)
        last_byte = lsb_bytes[n_full]
        tail = bytearray()
        if rem > 0:
            tail.extend([0x1B, rem - 1, last_byte & ((1 << rem) - 1)])
        last_bit = (last_byte >> rem) & 1
        tail.extend([
            0x4B, 0, 0x01 | (last_bit << 7),  # Exit1-DR
            0x4B, 1, 0b01,                    # Update-DR -> Idle
        ])
        self.bulk_out_a(bytes(tail))

    def read_status(self):
        self.sir(0x3C)
        self.runtest(2, 0.002)
        return self.sdr_int(32)

    def refresh_and_wait(self, timeout_s=3.5):
        """Trigger LSC_REFRESH (0x79) to cold-boot from external SPI Flash and wait until DONE=1 & BUSY=0."""
        self.sir(0xFF)
        self.runtest(4, 0.005)
        self.sir(0x79)
        self.runtest(2, 0.25)
        self.sir(0xFF)
        self.runtest(100, 0.25)

        deadline = time.time() + timeout_s
        st = 0
        while time.time() < deadline:
            st = self.read_status()
            done = (st >> 8) & 1
            busy = (st >> 12) & 1
            fail = (st >> 13) & 1
            if done and not busy:
                break
            if fail:
                break
            time.sleep(0.1)
        self.sir(0xFF)
        self.tms([1, 1, 1, 1, 1])
        done = (st >> 8) & 1
        busy = (st >> 12) & 1
        fail = (st >> 13) & 1
        cfg_err = (st >> 23) & 7
        print(
            f"[REFRESH] STATUS=0x{st:08X} (DONE={done}, BUSY={busy}, FAIL={fail}, CFG_ERR={cfg_err})",
            flush=True,
        )
        if not done or fail or cfg_err:
            raise RuntimeError(f"LSC_REFRESH failed: STATUS=0x{st:08X}")
        return st

    def play_svf(self, svf_path, tck_mhz=3.0):
        """Play a Diamond-generated SRAM Fast Configuration SVF safely (refuses NVCM/Feature writes)."""
        t0 = time.time()
        txt = open(svf_path, "r").read()
        lines = [l.strip() for l in txt.splitlines() if l.strip() and not l.strip().startswith("!")]
        stmts = [s.strip() for s in " ".join(lines).split(";") if s.strip()]

        self.init_jtag_a(tck_mhz=tck_mhz)
        self.tms([1, 1, 1, 1, 1, 0])

        for st in stmts:
            up = st.upper()
            if up.startswith(("HDR", "HIR", "TDR", "TIR", "ENDDR", "ENDIR", "FREQUENCY")):
                continue
            elif up.startswith("STATE"):
                if "RESET" in up:
                    self.tms([1, 1, 1, 1, 1])
                if "IDLE" in up:
                    self.tms([1, 1, 1, 1, 1, 0])
            elif up.startswith("RUNTEST"):
                m_tck = re.search(r"(\d+)\s+TCK", up)
                m_sec = re.search(r"([0-9.E+-]+)\s+SEC", up)
                ntck = int(m_tck.group(1)) if m_tck else 2
                dsec = float(m_sec.group(1)) if m_sec else 0.0
                self.runtest(ntck, dsec)
            elif up.startswith("SIR"):
                m_tdi = re.search(r"TDI\s*\(\s*([0-9A-Fa-f\s]+)\)", st)
                m_tdo = re.search(r"TDO\s*\(\s*([0-9A-Fa-f\s]+)\)", st)
                m_msk = re.search(r"MASK\s*\(\s*([0-9A-Fa-f\s]+)\)", st)
                ir = int(re.sub(r"\s+", "", m_tdi.group(1)), 16)
                if m_tdo:
                    got = self.sir(ir, read_tdo=True)
                    exp = int(re.sub(r"\s+", "", m_tdo.group(1)), 16)
                    msk = int(re.sub(r"\s+", "", m_msk.group(1)), 16) if m_msk else 0xFF
                    if (got & msk) != (exp & msk):
                        raise RuntimeError(f"SIR 0x{ir:02X} verify failed: got=0x{got:02X} exp=0x{exp:02X} msk=0x{msk:02X}")
                else:
                    self.sir(ir, read_tdo=False)
            elif up.startswith("SDR"):
                m_len = re.match(r"SDR\s+(\d+)", st, re.I)
                nbits = int(m_len.group(1))
                m_tdi = re.search(r"TDI\s*\(\s*([0-9A-Fa-f\s]+)\)", st)
                m_tdo = re.search(r"TDO\s*\(\s*([0-9A-Fa-f\s]+)\)", st)
                m_msk = re.search(r"MASK\s*\(\s*([0-9A-Fa-f\s]+)\)", st)
                hex_tdi = re.sub(r"\s+", "", m_tdi.group(1)) if m_tdi else "0"
                if m_tdo or nbits <= 64:
                    val = int(hex_tdi, 16)
                    got = self.sdr_int(nbits, val)
                    if m_tdo:
                        exp = int(re.sub(r"\s+", "", m_tdo.group(1)), 16)
                        msk = int(re.sub(r"\s+", "", m_msk.group(1)), 16) if m_msk else ((1 << nbits) - 1)
                        if (got & msk) != (exp & msk):
                            raise RuntimeError(
                                f"SDR({nbits}) verify failed: got=0x{got:X} exp=0x{exp:X} msk=0x{msk:X}"
                            )
                else:
                    nbytes = (nbits + 7) // 8
                    if len(hex_tdi) < nbytes * 2:
                        hex_tdi = hex_tdi.zfill(nbytes * 2)
                    elif len(hex_tdi) > nbytes * 2:
                        hex_tdi = hex_tdi[-(nbytes * 2):]
                    lsb_bytes = bytes.fromhex(hex_tdi)[::-1]
                    self.sdr_write_lsb_bytes(nbits, lsb_bytes)

        st = self.read_status()
        self.sir(0xFF)
        self.tms([1, 1, 1, 1, 1])
        done = (st >> 8) & 1
        fail = (st >> 13) & 1
        cfg_err = (st >> 23) & 7
        print(
            f"[SVF] Played {svf_path} in {time.time()-t0:.2f}s | "
            f"STATUS=0x{st:08X} (DONE={done}, FAIL={fail}, CFG_ERR={cfg_err})",
            flush=True,
        )
        if not done or fail or cfg_err:
            raise RuntimeError(f"SVF SRAM config failed: STATUS=0x{st:08X}")

    def close(self):
        self.s.close()


class JtagSpiFlash:
    """
    Direct External SPI Flash U6 programmer via MachXO3L hardware JTAG-to-SPI bridge
    (LSC_PROG_SPI 0x3A + key 0x68FE). Requires FEABITS MSPI=1 (e.g. 0x1820).
    Zero NVCM / Feature Row writes; erases only volatile SRAM during bridge session.
    """

    def __init__(self, dev: UsbIpFtdi2232, tck_mhz=3.0):
        self.dev = dev
        self.tck_mhz = tck_mhz

    def enter(self):
        self.dev.init_jtag_a(tck_mhz=self.tck_mhz)
        self.dev.tms([1, 1, 1, 1, 1, 0])
        self.dev.sir(0xE0)
        idc = self.dev.sdr_int(32)
        if idc != EXPECTED_IDCODE:
            raise RuntimeError(f"Unexpected IDCODE 0x{idc:08X} (expected 0x{EXPECTED_IDCODE:08X})")
        # Erase volatile SRAM ONLY so user logic releases U6 Bank 2 SPI pins
        self.dev.sir(0xC6)
        self.dev.sdr_int(8, 0x00)
        self.dev.runtest(2, 0.002)
        self.dev.sir(0x0E)
        self.dev.sdr_int(8, 0x01)
        self.dev.runtest(2, 0.2)
        self.dev.sir(0x26)
        self.dev.runtest(2, 0.01)
        self.dev.sir(0xFF)
        self.dev.runtest(4, 0.01)
        # Enter LSC_PROG_SPI (0x3A) with magic key 0x68FE (0xFE, 0x68)
        self.dev.sir(0x3A)
        self.dev.sdr_int(16, 0x68FE)
        self.dev.runtest(4, 0.002)
        self.wake()

    def exit_to_idle(self):
        self.dev.sir(0xFF)
        self.dev.runtest(4, 0.005)

    def _spi_write(self, tx_bytes: bytes):
        """Write-only SPI transaction (exact n*8 bits so CSSPIN rises on exact byte boundary)."""
        n = len(tx_bytes)
        rev = bytes(BITREV[b] for b in tx_bytes)
        self.dev.tms([1, 0, 0])  # Idle -> Shift-DR (CSSPIN LOW)
        if n > 1:
            body = rev[:-1]
            for off in range(0, len(body), 2048):
                chunk = body[off:off + 2048]
                ln = len(chunk) - 1
                self.dev.bulk_out_a(bytes([0x19, ln & 0xFF, (ln >> 8) & 0xFF]) + chunk)
        last = rev[-1]
        self.dev.bulk_out_a(bytes([
            0x1B, 6, last & 0x7F,
            0x4B, 0, 0x01 | (((last >> 7) & 1) << 7),  # 8th bit + TMS=1 -> Exit1-DR
            0x4B, 1, 0b01,                             # Update-DR -> Idle (CSSPIN HIGH)
        ]))

    def _spi_read_chunk(self, cmd_bytes: bytes, rx_len: int) -> bytes:
        """Full-duplex SPI read compensating for MachXO3L 0x3A 1-bit TDO pipeline lag."""
        tx = cmd_bytes + bytes(rx_len)
        n = len(tx)
        rev = bytes(BITREV[b] for b in tx)
        self.dev.tms([1, 0, 0])  # Idle -> Shift-DR (CSSPIN LOW)
        raw = bytearray()
        # Keep per-transfer USB/IP chunks <= 512B to avoid FTDI RX FIFO overflow
        for off in range(0, n, 512):
            chunk = rev[off:off + 512]
            ln = len(chunk) - 1
            self.dev.bulk_out_a(bytes([0x39, ln & 0xFF, (ln >> 8) & 0xFF]) + chunk + b"\x87")
            raw.extend(self.dev.read_exact_a(len(chunk)))
        # Clock 1 extra dummy bit with TMS=1 to capture final LSB delayed by 1 TCK
        self.dev.bulk_out_a(bytes([0x6B, 0, 0x01, 0x4B, 1, 0b01, 0x87]))
        extra = self.dev.read_exact_a(1)[0]
        extra_bit = (extra >> 7) & 1

        b_msb = [BITREV[b] for b in raw]
        shifted = bytearray(n)
        for i in range(n):
            next_msb = (b_msb[i + 1] >> 7) if (i + 1 < n) else extra_bit
            shifted[i] = ((b_msb[i] << 1) & 0xFF) | next_msb
        return bytes(shifted[len(cmd_bytes):])

    def wake(self):
        self._spi_write(b"\xab")
        time.sleep(0.002)

    def read_jedec(self) -> bytes:
        return self._spi_read_chunk(b"\x9f", 3)

    def read_sr(self):
        sr1 = self._spi_read_chunk(b"\x05", 1)[0]
        sr2 = self._spi_read_chunk(b"\x35", 1)[0]
        return sr1, sr2

    def wait_ready(self, timeout_s=5.0):
        deadline = time.time() + timeout_s
        while time.time() < deadline:
            sr1 = self._spi_read_chunk(b"\x05", 1)[0]
            if (sr1 & 0x01) == 0:
                return sr1
            time.sleep(0.005)
        raise TimeoutError("SPI Flash WIP timeout")

    def write_enable(self):
        self._spi_write(b"\x06")

    def unlock_all(self):
        sr1, _ = self.read_sr()
        if sr1 & 0x1C:
            print(f"[0x3A] Clearing block protect bits (SR1=0x{sr1:02X})...", flush=True)
            self.write_enable()
            self._spi_write(bytes([0x01, 0x00]))
            self.wait_ready(2.0)

    def erase_4k(self, addr):
        self.write_enable()
        self._spi_write(bytes([0x20, (addr >> 16) & 0xFF, (addr >> 8) & 0xFF, addr & 0xFF]))
        self.wait_ready(2.0)

    def erase_64k(self, addr):
        self.write_enable()
        self._spi_write(bytes([0xD8, (addr >> 16) & 0xFF, (addr >> 8) & 0xFF, addr & 0xFF]))
        self.wait_ready(5.0)

    def page_program(self, addr, data: bytes):
        assert 1 <= len(data) <= 256
        self.write_enable()
        self._spi_write(bytes([0x02, (addr >> 16) & 0xFF, (addr >> 8) & 0xFF, addr & 0xFF]) + data)
        self.wait_ready(1.0)

    def read_region(self, addr: int, length: int) -> bytes:
        out = bytearray()
        for off in range(0, length, 4096):
            a = addr + off
            sz = min(4096, length - off)
            out.extend(self._spi_read_chunk(bytes([0x03, (a >> 16) & 0xFF, (a >> 8) & 0xFF, a & 0xFF]), sz))
        return bytes(out)

    def write_and_verify(self, base_addr: int, data: bytes, label="region", use_4k=None):
        if base_addr & 0xFFF:
            raise ValueError(f"base_addr 0x{base_addr:06X} must be 4KB-aligned")
        t0 = time.time()
        if use_4k is None:
            use_4k = (len(data) <= 32768) or ((base_addr & 0xFFFF) != 0)

        if use_4k:
            end_addr = (base_addr + len(data) + 0xFFF) & ~0xFFF
            for sec in range(base_addr, end_addr, 0x1000):
                print(f"[0x3A] Erasing 4KB sector 0x{sec:06X} ({label})...", flush=True)
                self.erase_4k(sec)
        else:
            start_blk = base_addr & ~0xFFFF
            end_blk = (base_addr + len(data) + 0xFFFF) & ~0xFFFF
            for blk in range(start_blk, end_blk, 0x10000):
                print(f"[0x3A] Erasing 64KB block 0x{blk:06X} ({label})...", flush=True)
                self.erase_64k(blk)

        total_pages = (len(data) + 255) // 256
        prog_pages = 0
        for p in range(total_pages):
            off = p * 256
            page = data[off:off + 256]
            if all(b == 0xFF for b in page):
                continue
            self.page_program(base_addr + off, page)
            prog_pages += 1
            if prog_pages % 128 == 0 or p == total_pages - 1:
                print(
                    f"[0x3A] Programmed {p+1}/{total_pages} pages ({prog_pages} non-FF) "
                    f"[{time.time()-t0:.2f}s]",
                    flush=True,
                )

        t1 = time.time()
        rb = self.read_region(base_addr, len(data))
        if rb != data:
            for i in range(len(data)):
                if rb[i] != data[i]:
                    raise RuntimeError(
                        f"VERIFY MISMATCH ({label}) at +0x{i:06X} (flash 0x{base_addr+i:06X}): "
                        f"exp=0x{data[i]:02X} got=0x{rb[i]:02X}"
                    )
        sha = hashlib.sha256(rb).hexdigest()[:16]
        print(
            f"[0x3A] Verified {len(data)} B @ 0x{base_addr:06X} ({label}) PASS! "
            f"sha256={sha} (verify {time.time()-t1:.2f}s, total {time.time()-t0:.2f}s)",
            flush=True,
        )


class UartSpiFlash:
    """Legacy SRAM uart_spi_bridge fallback over FT2232H Channel B."""

    def __init__(self, dev: UsbIpFtdi2232):
        self.dev = dev
        self.dev.init_uart_b(115200)

    def ping(self):
        self.dev.uart_b_write(b"P")
        return self.dev.uart_b_read_exact(3, timeout_s=1.0)

    def cs_low(self):
        self.dev.uart_b_write(b"\x01")
        r = self.dev.uart_b_read_exact(1, timeout_s=1.0)
        if r != b"\x01":
            raise RuntimeError(f"CS low bad ack: {r.hex()}")

    def cs_high(self):
        self.dev.uart_b_write(b"\x02")
        r = self.dev.uart_b_read_exact(1, timeout_s=1.0)
        if r != b"\x02":
            raise RuntimeError(f"CS high bad ack: {r.hex()}")

    def write_bytes(self, data: bytes):
        assert 1 <= len(data) <= 256
        self.dev.uart_b_write(bytes([0x04, len(data) - 1]) + data)
        r = self.dev.uart_b_read_exact(1, timeout_s=2.0)
        if r != b"\xac":
            raise RuntimeError(f"SPI write bad ack: {r.hex()}")

    def read_bytes(self, n: int) -> bytes:
        assert 1 <= n <= 256
        self.dev.uart_b_write(bytes([0x05, n - 1]))
        return self.dev.uart_b_read_exact(n, timeout_s=2.0)

    def cmd_read(self, cmd: bytes, rx_len: int) -> bytes:
        self.cs_low()
        try:
            self.write_bytes(cmd)
            out = bytearray()
            rem = rx_len
            while rem > 0:
                c = min(64, rem)
                out.extend(self.read_bytes(c))
                rem -= c
            return bytes(out)
        finally:
            self.cs_high()

    def cmd_write(self, cmd: bytes, payload: bytes = b""):
        self.cs_low()
        try:
            self.write_bytes(cmd)
            for off in range(0, len(payload), 256):
                self.write_bytes(payload[off:off + 256])
        finally:
            self.cs_high()

    def wake(self):
        self.cmd_write(b"\xab")
        time.sleep(0.005)

    def read_jedec(self):
        return self.cmd_read(b"\x9f", 3)

    def read_sr(self):
        sr1 = self.cmd_read(b"\x05", 1)[0]
        sr2 = self.cmd_read(b"\x35", 1)[0]
        return sr1, sr2

    def wait_ready(self, timeout_s=5.0):
        deadline = time.time() + timeout_s
        while time.time() < deadline:
            sr1 = self.cmd_read(b"\x05", 1)[0]
            if (sr1 & 0x01) == 0:
                return sr1
            time.sleep(0.01)
        raise TimeoutError("SPI Flash WIP timeout")

    def write_enable(self):
        self.cmd_write(b"\x06")

    def unlock_all(self):
        sr1, _ = self.read_sr()
        if sr1 & 0x1C:
            print(f"[FLASH] Clearing block protect bits (SR1=0x{sr1:02X})...", flush=True)
            self.write_enable()
            self.cmd_write(bytes([0x01, 0x00]))
            self.wait_ready(2.0)

    def erase_64k(self, addr):
        self.write_enable()
        self.cmd_write(bytes([0xD8, (addr >> 16) & 0xFF, (addr >> 8) & 0xFF, addr & 0xFF]))
        self.wait_ready(5.0)

    def page_program(self, addr, data):
        assert 1 <= len(data) <= 256
        self.write_enable()
        self.cmd_write(bytes([0x02, (addr >> 16) & 0xFF, (addr >> 8) & 0xFF, addr & 0xFF]), data)
        self.wait_ready(1.0)

    def read_region(self, addr, length):
        self.cs_low()
        try:
            self.write_bytes(bytes([0x03, (addr >> 16) & 0xFF, (addr >> 8) & 0xFF, addr & 0xFF]))
            out = bytearray()
            rem = length
            while rem > 0:
                c = min(64, rem)
                out.extend(self.read_bytes(c))
                rem -= c
            return bytes(out)
        finally:
            self.cs_high()

    def write_and_verify(self, base_addr, data: bytes, label="region"):
        t0 = time.time()
        start_blk = base_addr & ~0xFFFF
        end_blk = (base_addr + len(data) + 0xFFFF) & ~0xFFFF
        for blk in range(start_blk, end_blk, 0x10000):
            print(f"[FLASH] Erasing 64KB block 0x{blk:06X} ({label})...", flush=True)
            self.erase_64k(blk)

        total_pages = (len(data) + 255) // 256
        prog_pages = 0
        for p in range(total_pages):
            off = p * 256
            page = data[off:off + 256]
            if all(b == 0xFF for b in page):
                continue
            self.page_program(base_addr + off, page)
            prog_pages += 1
            if prog_pages % 128 == 0 or p == total_pages - 1:
                print(
                    f"[FLASH] Programmed {p+1}/{total_pages} pages ({prog_pages} non-FF) "
                    f"[{time.time()-t0:.1f}s]",
                    flush=True,
                )

        t1 = time.time()
        rb = self.read_region(base_addr, len(data))
        if rb != data:
            for i in range(len(data)):
                if rb[i] != data[i]:
                    raise RuntimeError(
                        f"VERIFY MISMATCH ({label}) at +0x{i:06X} (flash 0x{base_addr+i:06X}): "
                        f"exp=0x{data[i]:02X} got=0x{rb[i]:02X}"
                    )
        sha = hashlib.sha256(rb).hexdigest()[:16]
        print(
            f"[FLASH] Verified {len(data)} B @ 0x{base_addr:06X} ({label}) PASS! "
            f"sha256={sha} (verify {time.time()-t1:.1f}s, total {time.time()-t0:.1f}s)",
            flush=True,
        )


def run_uart_smoke(dev: UsbIpFtdi2232, banner_dur=1.2):
    banner = dev.uart_b_read_for(banner_dur)
    print("=== BOOT BANNER ===", flush=True)
    print(banner.decode("utf-8", "replace"), flush=True)
    for ch in [b"i", b"r", b"d", b"t"]:
        dev.uart_b_write(ch)
        rep = dev.uart_b_read_for(0.35)
        print(f"=== CMD '{ch.decode()}' ===", flush=True)
        print(rep.decode("utf-8", "replace"), flush=True)


def main():
    ap = argparse.ArgumentParser(description="MachXO3L-6900C Path A (zero-sudo USB/IP) Flash & SoC Tool")
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=13240)
    ap.add_argument("--busid", default="1-1.3")
    sub = ap.add_subparsers(dest="cmd", required=True)

    # New hardware 0x3A JTAG-to-SPI direct subcommands
    p_jp = sub.add_parser("jtag-probe", help="Probe external SPI Flash U6 directly via hardware 0x3A bridge")
    p_jp.add_argument("--no-refresh", action="store_true", help="Do not trigger LSC_REFRESH after probe")

    p_jf = sub.add_parser("jtag-flash", help="Directly flash external SPI Flash U6 via hardware 0x3A bridge")
    p_jf.add_argument("--soc-bit", default="build/soc_top.bit", help="FPGA bitstream path (written to 0x000000)")
    p_jf.add_argument("--fw-bin", default="firmware/firmware.bin", help="RV32I firmware path (written to 0x040000)")
    p_jf.add_argument("--fw-only", action="store_true", help="Only update RV32I firmware @ 0x040000 (4KB sector erase, fast)")
    p_jf.add_argument("--bit-only", action="store_true", help="Only update FPGA bitstream @ 0x000000")
    p_jf.add_argument("--bin", dest="custom_bin", default=None, help="Custom binary file to write at --offset")
    p_jf.add_argument("--offset", type=lambda s: int(s, 0), default=0x040000, help="Target Flash offset for --bin (default 0x040000)")
    p_jf.add_argument("--no-refresh", action="store_true", help="Skip LSC_REFRESH cold-boot after flashing")
    p_jf.add_argument("--console", action="store_true", help="Capture 115200 UART boot banner & run smoke test after refresh")

    p_rf = sub.add_parser("refresh", help="Trigger LSC_REFRESH (0x79) to cold-boot from external SPI Flash U6")
    p_rf.add_argument("--console", action="store_true", help="Capture 115200 UART boot banner & run smoke test")

    # Legacy SRAM bridge / SRAM run subcommands
    p_probe = sub.add_parser("probe-u6", help="Load SRAM uart_spi_bridge SVF, ping, read U6 JEDEC & headers")
    p_probe.add_argument("--bridge-svf", default="/tmp/bridge_sram.svf")

    p_flash = sub.add_parser("flash-u6", help="Program U6 via legacy SRAM uart_spi_bridge")
    p_flash.add_argument("--bridge-svf", default="/tmp/bridge_sram.svf")
    p_flash.add_argument("--soc-bit", default="build/soc_top.bit")
    p_flash.add_argument("--fw-bin", default="firmware/firmware.bin")
    p_flash.add_argument("--skip-bridge-load", action="store_true")

    p_run = sub.add_parser("run-soc", help="Load SoC SVF to volatile SRAM and test UART console")
    p_run.add_argument("--soc-svf", default="build/soc_top.svf")

    args = ap.parse_args()
    dev = UsbIpFtdi2232(host=args.host, port=args.port, busid=args.busid)
    try:
        if args.cmd == "jtag-probe":
            fl = JtagSpiFlash(dev)
            fl.enter()
            jedec = fl.read_jedec()
            sr1, sr2 = fl.read_sr()
            hdr0 = fl.read_region(0x000000, 32)
            hdr4 = fl.read_region(0x040000, 32)
            print(f"[0x3A] JEDEC ID  : 0x{jedec.hex().upper()} (mfr=0x{jedec[0]:02X}, type=0x{jedec[1]:02X}, cap=0x{jedec[2]:02X})")
            print(f"[0x3A] SR1/SR2   : SR1=0x{sr1:02X}, SR2=0x{sr2:02X}")
            print(f"[0x3A] @0x000000 : {hdr0.hex()}")
            print(f"[0x3A] @0x040000 : {hdr4.hex()}")
            fl.exit_to_idle()
            if not args.no_refresh:
                dev.refresh_and_wait()

        elif args.cmd == "jtag-flash":
            if args.fw_only and args.bit_only:
                raise SystemExit("ERROR: --fw-only and --bit-only are mutually exclusive")
            fl = JtagSpiFlash(dev)
            fl.enter()
            jedec = fl.read_jedec()
            print(f"[0x3A] U6 JEDEC ID: 0x{jedec.hex().upper()}", flush=True)
            if jedec in (b"\x00\x00\x00", b"\xff\xff\xff"):
                raise RuntimeError(f"Invalid JEDEC ID 0x{jedec.hex().upper()} (check FEABITS MSPI=1)")
            fl.unlock_all()

            if args.custom_bin:
                blob = open(args.custom_bin, "rb").read()
                fl.write_and_verify(args.offset, blob, f"Custom({args.custom_bin})")
            elif args.fw_only:
                fw_data = open(args.fw_bin, "rb").read()
                fl.write_and_verify(0x040000, fw_data, "RV32I Firmware", use_4k=True)
            elif args.bit_only:
                bit_data = open(args.soc_bit, "rb").read()
                fl.write_and_verify(0x000000, bit_data, "FPGA Bitstream", use_4k=False)
            else:
                bit_data = open(args.soc_bit, "rb").read()
                fw_data = open(args.fw_bin, "rb").read()
                fl.write_and_verify(0x000000, bit_data, "FPGA Bitstream", use_4k=False)
                fl.write_and_verify(0x040000, fw_data, "RV32I Firmware", use_4k=True)

            fl.exit_to_idle()
            if not args.no_refresh:
                if args.console:
                    dev.init_uart_b(115200)
                dev.refresh_and_wait()
                if args.console:
                    run_uart_smoke(dev)

        elif args.cmd == "refresh":
            if args.console:
                dev.init_uart_b(115200)
            dev.init_jtag_a(tck_mhz=3.0)
            dev.tms([1, 1, 1, 1, 1, 0])
            dev.refresh_and_wait()
            if args.console:
                run_uart_smoke(dev)

        elif args.cmd == "probe-u6":
            dev.play_svf(args.bridge_svf)
            time.sleep(0.1)
            fl = UartSpiFlash(dev)
            pong = fl.ping()
            print(f"[BRIDGE] Ping reply: {pong!r}", flush=True)
            if pong != b"OK!":
                raise RuntimeError(f"Unexpected ping reply: {pong!r}")
            fl.wake()
            jedec = fl.read_jedec()
            sr1, sr2 = fl.read_sr()
            hdr0 = fl.read_region(0x000000, 32)
            hdr4 = fl.read_region(0x040000, 32)
            print(f"[U6] JEDEC ID   : 0x{jedec.hex().upper()} (mfr=0x{jedec[0]:02X}, type=0x{jedec[1]:02X}, cap=0x{jedec[2]:02X})")
            print(f"[U6] SR1/SR2    : SR1=0x{sr1:02X}, SR2=0x{sr2:02X}")
            print(f"[U6] @0x000000  : {hdr0.hex()}")
            print(f"[U6] @0x040000  : {hdr4.hex()}")

        elif args.cmd == "flash-u6":
            if not args.skip_bridge_load:
                dev.play_svf(args.bridge_svf)
                time.sleep(0.1)
            fl = UartSpiFlash(dev)
            assert fl.ping() == b"OK!", "Bridge ping failed"
            fl.wake()
            jedec = fl.read_jedec()
            print(f"[U6] JEDEC ID: 0x{jedec.hex().upper()}", flush=True)
            if jedec in (b"\x00\x00\x00", b"\xff\xff\xff"):
                raise RuntimeError(f"Invalid JEDEC ID: {jedec.hex()}")
            fl.unlock_all()
            bit_data = open(args.soc_bit, "rb").read()
            fw_data = open(args.fw_bin, "rb").read()
            fl.write_and_verify(0x000000, bit_data, "FPGA Bitstream")
            fl.write_and_verify(0x040000, fw_data, "RV32I Firmware")

        elif args.cmd == "run-soc":
            dev.init_uart_b(115200)
            dev.play_svf(args.soc_svf)
            run_uart_smoke(dev, banner_dur=1.5)
    finally:
        dev.close()


if __name__ == "__main__":
    main()
