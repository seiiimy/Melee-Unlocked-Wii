#!/usr/bin/env python3
"""Copies main.dol out of a GameCube disc image (ISO): the DOL's offset is the
u32 at 0x420; its size is the end of its furthest section."""
import struct, sys
iso, out = sys.argv[1], sys.argv[2]
with open(iso, 'rb') as f:
    f.seek(0); game = f.read(6)
    f.seek(0x420); dol_off = struct.unpack('>I', f.read(4))[0]
    f.seek(dol_off); hdr = f.read(0x100)
    offs = struct.unpack('>18I', hdr[0:0x48]); sizes = struct.unpack('>18I', hdr[0x90:0xD8])
    size = max(o + s for o, s in zip(offs, sizes) if s)
    f.seek(dol_off); dol = f.read(size)
open(out, 'wb').write(dol)
print(f'{game.decode()} main.dol: {size} bytes at 0x{dol_off:x}')
