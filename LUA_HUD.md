# Resolution-independent Lua drawing

Use `gui.hd` inside `gui.register` for overlays that need to stay sharp at recording resolution. Scripts submit geometry once per GUI callback. AGG rasterizes the shapes into each destination at its own pixel dimensions. Neither the rasterizer nor the example depends on a particular game, font installation, graphics driver or external artwork.

## A script for both hosts

Save this as `overlay.lua` and open a game. The diagonal line and the hole in the shield should stay smooth when you increase the GPU resolution. The blue indicator appears on the lower screen.

```lua
assert(gui and gui.hd and gui.hd.version == 1, "This script needs gui.hd v1")
local hd = gui.hd
gui.register(function()
  local pressed = joypad.get(1).A
  hd.canvas(640, 360, "top")
  hd.rect(12, 12, 152, 62, 0x141820cc, 0xffffffff, 3, 10)
  hd.path({
    {24,24, 66,24, 66,47, 45,63, 24,47},
    {37,33, 53,33, 53,44, 45,51, 37,44}
  }, {24,63, 0xffed94ff,0xff963fff,0xff4116ff}, 0x000000ff, 3)
  hd.line(76, 57, 110, 30, 0xffffffff, 3)
  hd.ellipse(120, 27, 30, 30, pressed and 0xffffffff or 0x00000060, 0xffffffff, 2)
  hd.canvas(640, 360, "bottom")
  hd.ellipse(16, 16, 24, 24, 0x389cffff)
end)
```

## Windows

Build the Windows solution as usual. The existing Lua console supplies `gui.hd` alongside the classic `gui` and `agg` functions. Select a GPU resolution multiplier in the 3D settings, open the script, and use AVI recording. At 6× the WiDeScreen framebuffer measures 3840×2160 per screen. Increasing just the window size enlarges the existing framebuffer.

The recording path draws onto a separate RGBA copy at GPU resolution before emulator status text. The display path draws on a BGRA preview copy after any display filter. Both paths reuse the same commands. Classic Lua drawings appear above the vector layer and retain their original resolution. DirectDraw keeps its original filter order for frames without vector commands.

## Linux GTK3

The Meson option `lua-hud` defaults to off. Install the usual GTK3 build dependencies plus libagg and Lua 5.4 or 5.3 development files. The following example uses Debian or Ubuntu package names. The x264 executable handles video recording. FFmpeg and ffprobe enable the recording test.

```sh
sudo apt install g++ meson ninja-build pkg-config libsdl2-dev libglib2.0-dev libpcap-dev \
  zlib1g-dev libgtk-3-dev libagg-dev liblua5.4-dev x264 ffmpeg
meson setup build desmume/src/frontend/posix -Dfrontend-gtk=true -Dlua-hud=true
meson compile -C build
meson test -C build --print-errorlogs
DESMUME_LUA_HUD="$PWD/overlay.lua" build/gtk/desmume "/path/to/game.nds"
```

GTK3 loads one script on ROM open or reset. Use a trusted script with an absolute path. It runs with the standard Lua libraries and the user's file access. Leave the environment variable unset for normal operation. An error disables the script and prints a diagnostic to stderr. This host implements the following subset of the Windows API.

- `emu.registerafter(fn)` and `gui.register(fn)` replace a callback and return the previous one. Pass `nil` to remove it. Sample data in the first callback and draw in the second.
- `joypad.get(1)` returns the final button state with the Windows button names. `bit.band` and `bit.rshift` operate on 32-bit values.
- `memory.readbyte`, `memory.readword` and `memory.readdword` read unsigned values. The `signed` and `unsigned` suffixes are supported. `memory.writebyte`, `memory.writeword` and `memory.writedword` update emulated main RAM. Access is limited to complete values within `0x02000000` through `0x023fffff`. Other reads return zero and writes have no effect.
- GTK3 has no Windows Lua console, bitmap GUI functions or keyboard editor. GTK2, CLI, libretro and Cocoa are outside the scope of this host.

Set GPU scale before starting video recording with a HUD active. GTK3 uses the DS 256×192 basis for each screen. At 5× the two screens occupy 1280×1920 together. The x264 path receives both screens stacked vertically, with the Lua overlay before display filters and the emulator OSD. It records lossless RGB at 60 fps. A script error or a change to the recording dimensions ends capture. Audio remains a separate recording. The older recording path is used when no script is active.

## Timing

A redraw is not a clock. Only advance counters, sample positions or update history in an emulation callback. A paused window can repaint repeatedly and skipped frames can have no GUI callback at all.

- Windows runs the GUI callback inside the emulation step for AVI and single-core display. A threaded preview can request it later. For a live indicator, read the current buttons in the GUI callback, as above.
- GTK3 runs the after callback and then the drawing callback once per emulated frame. A paused redraw reuses the painted image.
- For a deliberately delayed overlay, stage the next buffered snapshot in `emu.registerbefore` on Windows and advance the queue in `emu.registerafter` on both hosts. This keeps the same snapshot visible on either side of the after callback without changing the timing of existing scripts.

## Drawing contract

All coordinates are logical units, starting at the upper left and increasing rightward and downward. Each new callback starts with a 640×360 canvas on the top screen. Changing canvas affects subsequent commands only. Each screen clips independently. There is no implicit DS touch-screen origin offset.

| Function | Meaning |
| --- | --- |
| `canvas(width, height [, screen])` | Select logical dimensions and `"top"` (default) or `"bottom"`. |
| `line(x1, y1, x2, y2, color [, width])` | Open segment with round caps. |
| `rect(x, y, w, h, fill [, stroke, width, radius])` | Rectangle with optional rounded corners. |
| `ellipse(x, y, w, h, fill [, stroke, width])` | Ellipse in a bounding rectangle. |
| `path(contours, fill [, stroke, width])` | Closed polygons. Each contour is a flat list of at least three x,y pairs. Even-odd fill creates holes. |

Use `0xRRGGBBAA` for colors. The last byte gives opacity from `00` to `ff`. A fill may also be `{y0, y1, first, middle, last}` for a three-stop vertical gradient in canvas units with `y1 > y0`. Colors extend outside the end stops. Pass `nil` for an absent fill or stroke. Strokes default to width 1 and have round joins. The stroke is drawn first, then the fill covers its inner half. Width follows the smaller axis scale if the target has a different aspect ratio.

The host rejects calls outside the GUI callback, invalid numbers and malformed contours. Limits are 4,096 commands and 65,536 path vertices per frame, 256 contours per path, coordinates from −65,536 to 65,536, positive canvas dimensions from 1 to 65,536 and stroke widths from 0.001 to 4,096.

## Testing

The standalone test needs only Lua and AGG. On Linux run it from the repository root.

```sh
c++ -std=c++14 -Idesmume/src tools/test_lua_hud.cpp $(pkg-config --cflags --libs lua5.4 libagg) -o test-lua-hud
./test-lua-hud
```

The same test runs against bundled Lua 5.1 and AGG in Windows CI. It checks channel order, screen isolation, padded rows, holes, gradients, invalid commands, frame reset and fractional edge coverage at 1× and 6×. GTK3 also has ROM-free tests for the callback and RAM bridge and for pixel-exact output after an x264 encode and decode.
