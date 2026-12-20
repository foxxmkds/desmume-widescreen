# SPDX-License-Identifier: GPL-2.0-or-later
"""Verify the stacked Lua HUD output from a real x264 encode, without a ROM."""
import subprocess
import sys
import tempfile
from pathlib import Path

with tempfile.TemporaryDirectory() as directory:
    recording = Path(directory) / "hud.mkv"
    subprocess.run([sys.argv[1], Path(__file__).with_name("lua-hud.lua"), recording], check=True)
    size = subprocess.check_output([
        "ffprobe", "-v", "error", "-show_entries", "stream=width,height",
        "-of", "csv=p=0", recording,
    ]).strip()
    if size != b"640,720":
        raise SystemExit(f"Unexpected recording dimensions {size!r}")
    decoded = subprocess.check_output([
        "ffmpeg", "-v", "error", "-i", recording, "-pix_fmt", "rgb24", "-f", "rawvideo", "-",
    ])
    screen = 640 * 360
    red = b"\xff\0\0" * screen
    black = b"\0\0\0" * screen
    blue = b"\0\0\xff" * screen
    if decoded != red + black + black + blue:
        raise SystemExit("Expected two complete frames with a red top screen then a blue bottom screen")
