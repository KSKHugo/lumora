#!/usr/bin/env python3
"""Baut winzige, eigene Test-ROMs (keine fremden Inhalte):
  tests/roms/lumora-test.gbc  – Game Boy Color: Farbwechsel, Ton, Taste A → Blau
  tests/roms/lumora-test.gba  – GBA: Farbmuster, Ton, Taste A → invertiert
  tests/roms/lumora-test.nes  – NES: Farbwechsel, Ton, Taste A → Rot
  tests/roms/lumora-test.sms  – Master System: Farbwechsel, Taste 1 → Rot
  tests/roms/lumora-test.sfc  – SNES: roter Hintergrund (prüft die Farbreihenfolge)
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

# ---------------------------------------------------------------- Mini-Assembler
class Asm:
    def __init__(self, base):
        self.base, self.code, self.labels, self.fix = base, bytearray(), {}, []
    def b(self, *xs): self.code.extend(xs)
    def label(self, n): self.labels[n] = self.base + len(self.code)
    def rel(self, op, n): self.b(op, 0); self.fix.append(("rel", len(self.code) - 1, n))
    def abs16(self, op, n): self.b(op, 0, 0); self.fix.append(("abs", len(self.code) - 2, n))
    def done(self):
        for kind, pos, n in self.fix:
            t = self.labels[n]
            if kind == "rel":
                self.code[pos] = (t - (self.base + pos + 1)) & 0xFF
            else:
                self.code[pos:pos + 2] = struct.pack("<H", t)
        return bytes(self.code)

# ---------------------------------------------------------------- NES (6502, Mapper 0)
def nes_rom():
    a = Asm(0xC000)
    a.label("reset")
    a.b(0x78, 0xD8, 0xA2, 0x40, 0x8E, 0x17, 0x40, 0xA2, 0xFF, 0x9A, 0xE8)        # sei cld; APU-IRQ aus; Stack
    a.b(0x8E, 0x00, 0x20, 0x8E, 0x01, 0x20, 0x8E, 0x10, 0x40)                     # PPU aus, DMC aus
    for n in ("vb1", "vb2"):
        a.label(n); a.b(0x2C, 0x02, 0x20); a.rel(0x10, n)                        # zwei VBlanks abwarten
    a.b(0xA9, 0x01, 0x8D, 0x15, 0x40, 0xA9, 0xBF, 0x8D, 0x00, 0x40)              # Rechteck 1: an, 50 %, Lautstärke 15
    a.b(0xA9, 0xFD, 0x8D, 0x02, 0x40, 0xA9, 0x00, 0x8D, 0x03, 0x40)              # Tonhöhe, Start
    a.label("main")
    a.b(0x2C, 0x02, 0x20); a.rel(0x10, "main")                                   # auf VBlank warten
    a.b(0xA9, 0x3F, 0x8D, 0x06, 0x20, 0xA9, 0x00, 0x8D, 0x06, 0x20)              # PPU-Adresse $3F00
    a.b(0xA9, 0x01, 0x8D, 0x16, 0x40, 0xA9, 0x00, 0x8D, 0x16, 0x40)              # Controller abtasten
    a.b(0xAD, 0x16, 0x40, 0x29, 0x01); a.rel(0xF0, "nopress")                    # Taste A?
    a.b(0xA9, 0x16); a.abs16(0x4C, "write")                                      # A: Rot
    a.label("nopress")
    a.b(0xA5, 0x00, 0x4A, 0x4A, 0x4A, 0x29, 0x3F)                                # Farbe = (Frame >> 3) & 63
    a.label("write")
    a.b(0x8D, 0x07, 0x20)                                                        # Hintergrundfarbe schreiben
    a.b(0xA9, 0x00, 0x8D, 0x06, 0x20, 0x8D, 0x06, 0x20, 0x8D, 0x05, 0x20, 0x8D, 0x05, 0x20)
    a.b(0xA9, 0x0A, 0x8D, 0x01, 0x20, 0xE6, 0x00); a.abs16(0x4C, "main")
    prg = bytearray(16 * 1024)
    code = a.done()
    prg[:len(code)] = code
    prg[0x3FFA:0x4000] = struct.pack("<HHH", 0xC000, 0xC000, 0xC000)              # NMI, RESET, IRQ
    header = b"NES\x1a" + bytes([1, 1, 0, 0]) + bytes(8)
    return header + bytes(prg) + bytes(8 * 1024)

# ---------------------------------------------------------------- Master System (Z80)
def sms_rom():
    a = Asm(0x0000)
    a.b(0xF3, 0xED, 0x56, 0x31, 0xF0, 0xDF, 0x06, 0x00)                          # di; im 1; sp; b = 0
    for reg, val in ((0, 0x04), (1, 0xC0)):                                       # Mode 4, Bildschirm an
        a.b(0x3E, val, 0xD3, 0xBF, 0x3E, 0x80 | reg, 0xD3, 0xBF)
    a.label("loop")
    a.b(0xDB, 0xBF, 0xCB, 0x7F); a.rel(0x28, "loop")                              # auf Frame-Flag warten
    a.b(0x3E, 0x00, 0xD3, 0xBF, 0x3E, 0xC0, 0xD3, 0xBF)                          # CRAM-Adresse 0
    a.b(0xDB, 0xDC, 0xCB, 0x67); a.rel(0x20, "nopress")                          # Taste 1 (aktiv low)
    a.b(0x3E, 0x03); a.rel(0x18, "write")                                        # gedrückt: Rot
    a.label("nopress")
    a.b(0x78, 0x0F, 0x0F, 0xE6, 0x3F)                                            # Farbe = (b >> 2) & 63
    a.label("write")
    a.b(0xD3, 0xBE, 0x04); a.rel(0x18, "loop")
    rom = bytearray(32 * 1024)
    code = a.done()
    rom[:len(code)] = code
    rom[0x66:0x68] = bytes([0xED, 0x45])                                          # NMI (Pause): retn
    rom[0x7FF0:0x7FF8] = b"TMR SEGA"
    return bytes(rom)

def snes_rom():
    # LoROM, 32 KB. Hintergrundfarbe (CGRAM 0) = reines Rot. Erscheint sie blau,
    # sind Rot und Blau vertauscht.
    code = bytes([
        0x78, 0x18, 0xFB,              # sei; clc; xce  (nativer Modus)
        0xE2, 0x20,                    # sep #$20       (A 8 Bit)
        0xA9, 0x8F, 0x8D, 0x00, 0x21,  # Bildschirm aus (Force Blank)
        0x9C, 0x21, 0x21,              # CGADD = 0
        0xA9, 0x1F, 0x8D, 0x22, 0x21,  # Farbe low:  R = 31 (BGR555)
        0x9C, 0x22, 0x21,              # Farbe high: G = B = 0
        0xA9, 0x0F, 0x8D, 0x00, 0x21,  # Bildschirm an, volle Helligkeit
        0x80, 0xFE,                    # Endlosschleife
    ])
    rom = bytearray(32 * 1024)
    rom[:len(code)] = code
    rom[0x7FC0:0x7FD5] = b"LUMORA TEST".ljust(21)
    rom[0x7FD5] = 0x20                 # LoROM
    rom[0x7FD7] = 0x05                 # 32 KB
    rom[0x7FD9] = 0x01                 # Nordamerika (NTSC)
    rom[0x7FDA] = 0x33
    for vec in range(0x7FE4, 0x8000, 2):
        rom[vec:vec + 2] = bytes([0x1A, 0x80])  # alle Vektoren → Endlosschleife
    rom[0x7FFC:0x7FFE] = bytes([0x00, 0x80])    # Reset → $8000
    rom[0x7FDC:0x7FE0] = bytes([0xFF, 0xFF, 0x00, 0x00])
    csum = sum(rom) & 0xFFFF
    rom[0x7FDC:0x7FE0] = bytes([~csum & 0xFF, (~csum >> 8) & 0xFF, csum & 0xFF, csum >> 8])
    return bytes(rom)

OUT.mkdir(parents=True, exist_ok=True)
(OUT / "lumora-test.sfc").write_bytes(snes_rom())
(OUT / "lumora-test.nes").write_bytes(nes_rom())
(OUT / "lumora-test.sms").write_bytes(sms_rom())
(OUT / "lumora-test.gbc").write_bytes(gb_rom())
(OUT / "lumora-test.gba").write_bytes(gba_rom())
print("geschrieben:", *(p.name for p in OUT.iterdir()))
