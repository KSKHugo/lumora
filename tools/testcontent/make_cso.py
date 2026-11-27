#!/usr/bin/env python3
"""Wandelt ein ISO in ein CSO (CISO v1, zlib raw deflate, Blockgröße 2048) um."""
import struct, sys, zlib
src, dst = sys.argv[1], sys.argv[2]
data = open(src, "rb").read()
blocks = (len(data) + 2047) // 2048
index, body = [], bytearray()
base = 24 + (blocks + 1) * 4
for i in range(blocks):
    raw = data[i * 2048:(i + 1) * 2048].ljust(2048, b"\0")
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    comp = c.compress(raw) + c.flush()
    index.append(base + len(body) if len(comp) < 2048 else (base + len(body)) | 0x80000000)
    body += comp if len(comp) < 2048 else raw
index.append(base + len(body))
with open(dst, "wb") as f:
    f.write(b"CISO" + struct.pack("<IQIBBH", 24, blocks * 2048, 2048, 1, 0, 0))
    f.write(struct.pack(f"<{len(index)}I", *index))
    f.write(body)
