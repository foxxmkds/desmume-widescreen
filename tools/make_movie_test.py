#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Writes test.nds and test.dsm into a folder: make_movie_test.py <folder>

The game fills both screens with green while A is held and with blue otherwise.
The movie holds A from its second second on. No Nintendo code is included."""
import struct
import sys
from pathlib import Path

ARM9 = [
    0xE3A00301,  #       mov   r0, #0x04000000
    0xE59F103C,  #       ldr   r1, =0x8003
    0xE5801304,  #       str   r1, [r0, #0x304]   both screens on
    0xE3A01801,  #       mov   r1, #0x10000
    0xE5801000,  #       str   r1, [r0]           top: background colour only
    0xE2802A01,  #       add   r2, r0, #0x1000
    0xE5821000,  #       str   r1, [r2]           bottom: the same
    0xE3A04405,  #       mov   r4, #0x05000000
    0xE3A05B1F,  #       mov   r5, #0x7C00        blue
    0xE3A06E3E,  #       mov   r6, #0x03E0        green
    0xE2847B01,  #       add   r7, r4, #0x400     palette of the bottom screen
    0xE5901130,  # loop: ldr   r1, [r0, #0x130]   keys, 0 = held
    0xE3110001,  #       tst   r1, #1
    0x01C460B0,  #       strheq r6, [r4]
    0x11C450B0,  #       strhne r5, [r4]
    0x01C760B0,  #       strheq r6, [r7]
    0x11C750B0,  #       strhne r5, [r7]
    0xEAFFFFF8,  #       b     loop
    0x00008003,
]
ARM7 = [0xEAFFFFFE]  # b .

folder = Path(sys.argv[1])
rom = bytearray(0x8000)
rom[0:16] = b"MOVIETEST".ljust(12, b"\0") + b"TEST"
struct.pack_into("<4I", rom, 0x20, 0x200, 0x02000000, 0x02000000, 4 * len(ARM9))
struct.pack_into("<4I", rom, 0x30, 0x400, 0x03800000, 0x03800000, 4 * len(ARM7))
struct.pack_into("<2I", rom, 0x80, len(rom), 0x200)
struct.pack_into(f"<{len(ARM9)}I", rom, 0x200, *ARM9)
struct.pack_into(f"<{len(ARM7)}I", rom, 0x400, *ARM7)
(folder / "test.nds").write_bytes(rom)

frame = "|0|%s000 000 0 000|\n"
movie = "version 1\n" + frame % ("." * 13) * 60 + frame % ".......A....." * 20000
(folder / "test.dsm").write_bytes(movie.encode())
