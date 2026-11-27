#!/usr/bin/env python3
"""Baut zwei winzige, eigene Test-ROMs (keine fremden Inhalte):
  tests/roms/lumora-test.gbc  – Game Boy Color: Farbwechsel, Ton, Taste A → Blau
  tests/roms/lumora-test.gba  – GBA: Farbmuster, Ton, Taste A → invertiert
Benötigt für den GBA-Teil clang mit ARM-Ziel (auf macOS vorhanden)."""
import pathlib, struct, subprocess, tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "tests" / "roms"

# ---------------------------------------------------------------- Game Boy (SM83)
def gb_rom():
    code, labels, fixups = bytearray(), {}, []
    def emit(*b): code.extend(b)
    def label(n): labels[n] = len(code)
    def jr(op, n): emit(op, 0); fixups.append((len(code) - 1, n))
    ldh_w = lambda reg, val: emit(0x3E, val, 0xE0, reg)          # ld a,val ; ldh (reg),a
    for reg, val in [(0x26, 0x80), (0x24, 0x77), (0x25, 0xFF), (0x11, 0x80), (0x12, 0xF3), (0x13, 0x83), (0x14, 0x87)]:
        ldh_w(reg, val)                                            # Ton: Kanal 1
    emit(0x01, 0x00, 0x00)                                         # ld bc,0
    label("loop")
    emit(0xF0, 0x44, 0xFE, 0x90); jr(0x20, "loop")                 # warten bis LY == 144
    emit(0x3E, 0x10, 0xE0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xE6, 0x01)   # Aktionstasten lesen, Bit A
    jr(0x20, "nopress")
    emit(0x01, 0x00, 0x7C)                                         # A gedrückt: bc = Blau
    label("nopress")
    emit(0x3E, 0x80, 0xE0, 0x68)                                   # BCPS = Index 0, auto-inc
    emit(0x79, 0xE0, 0x69, 0x78, 0xE0, 0x69)                       # Farbe schreiben
    emit(0x03, 0x03, 0x03)                                         # bc += 3
    label("wait")
    emit(0xF0, 0x44, 0xFE, 0x90); jr(0x28, "wait")                 # VBlank verlassen
    jr(0x18, "loop")
    for pos, name in fixups:
        code[pos] = (labels[name] - (pos + 1)) & 0xFF

    rom = bytearray(32 * 1024)
    rom[0x100:0x104] = bytes([0x00, 0xC3, 0x50, 0x01])            # nop ; jp 0x150
    rom[0x134:0x13F] = b"LUMORA TEST"
    rom[0x143] = 0x80                                              # CGB-kompatibel
    rom[0x147] = rom[0x148] = rom[0x149] = 0
    rom[0x150:0x150 + len(code)] = code
    chk = 0
    for b in rom[0x134:0x14D]:
        chk = (chk - b - 1) & 0xFF
    rom[0x14D] = chk
    total = sum(rom) - rom[0x14E] - rom[0x14F]
    rom[0x14E:0x150] = struct.pack(">H", total & 0xFFFF)
    return bytes(rom)

# ---------------------------------------------------------------- GBA (ARM)
def elf_text(path):
    data = pathlib.Path(path).read_bytes()
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    secs = [struct.unpack_from("<IIIIIIIIII", data, shoff + i * shentsize) for i in range(shnum)]
    strtab = secs[shstrndx]
    name = lambda s: data[strtab[4] + s[0]: data.index(b"\0", strtab[4] + s[0])].decode()
    for s in secs:
        if name(s) == ".text":
            return data[s[4]: s[4] + s[5]]
    raise SystemExit(".text nicht gefunden")

def gba_rom():
    with tempfile.TemporaryDirectory() as d:
        obj = pathlib.Path(d) / "gba.o"
        subprocess.run(["clang", "--target=armv4t-none-eabi", "-c", str(ROOT / "tools/testroms/gba_test.s"), "-o", str(obj)], check=True)
        text = bytearray(elf_text(obj))
    text[0xA0:0xAC] = b"LUMORA TEST "
    text[0xAC:0xB0] = b"LMRT"
    text[0xB0:0xB2] = b"00"
    text[0xB2] = 0x96
    text[0xBD] = (-(sum(text[0xA0:0xBD]) + 0x19)) & 0xFF
    rom = bytes(text) + bytes(64 * 1024 - len(text))
    return rom

OUT.mkdir(parents=True, exist_ok=True)
(OUT / "lumora-test.gbc").write_bytes(gb_rom())
(OUT / "lumora-test.gba").write_bytes(gba_rom())
print("geschrieben:", *(p.name for p in OUT.iterdir()))
