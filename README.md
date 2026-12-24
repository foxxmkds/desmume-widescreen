# DeSmuME WiDeScreen 1.1.1

This fork of [mkdasher’s WiDeScreen Edition](https://github.com/mkdasher/desmume-widescreen/tree/1.0.0) keeps mkdasher’s widescreen and Lua recording changes and adds optional PNG texture pack support to DeSmuME’s software 3D renderer.

> **Releases:** [`1.1.1`](https://github.com/foxxmkds/desmume-widescreen/releases/tag/1.1.1) is the stable release (Windows, Linux, and interface libraries). If you want to **choose a texture pack in a window**, or need the **macOS `DeSmuME.app`** or the **DeSmuME `0.9.14`** core, take the test version [`1.2.0-rc2`](https://github.com/foxxmkds/desmume-widescreen/releases/tag/1.2.0-rc2).

## New in 1.2.0-rc2: no terminal needed

1. Download [`1.2.0-rc2`](https://github.com/foxxmkds/desmume-widescreen/releases/tag/1.2.0-rc2) for Windows, Linux (Ubuntu 24.04 or similarly new) or macOS 12 and newer, and unzip it.
2. Start DeSmuME. On Linux, that is `desmume` in the `gtk` folder. Open **HD Texture Packs**. It is in the **Config** menu on Windows and Linux, and in the **Emulation** menu on macOS.
3. Tick **Enable texture pack**, choose the folder with the PNG files and select **Apply / Reload**.

![The HD Texture Packs window on a Mac: statistics at the top, then a checkbox and a folder for the pack and another pair for captured textures](docs/texture-pack-window.webp)

Something doesn't work? [This guide](https://github.com/foxxmkds/nds-texture-studio/blob/main/docs/load-a-pack.md) covers the most common problems. You can make a pack from your own game in your browser with [NDS Texture Studio](https://foxxmkds.github.io/nds-texture-studio/).

## Quick start with version 1.1.1

![How a DeSmuME texture pack works](docs/texture-pack-example.png)

1. **Download DeSmuME WiDeScreen** from [Releases](https://github.com/foxxmkds/desmume-widescreen/releases) (`win-x64` or `linux-x64` from `1.1.1`, or `macos-universal` `DeSmuME.app` from `1.2.0-rc1`) and unzip it.
2. **Make sure DeSmuME is using the `SoftRasterizer` 3D renderer** *(usually already the default — OpenGL ignores texture packs)*:
   - **Windows:** `Config` → `3D Settings` → **3D Rendering Engine** → `SoftRasterizer` → `OK`
   - **Linux (GTK):** `Config` → `Graphics settings` → `SoftRasterizer` *(or pass `--3d-engine=1` to `desmume-cli`)*
   - **macOS (`DeSmuME.app`, `1.2.0-rc1`):** `Emulation` → `Show 3D Rendering Settings...` → **3D Rendering Engine** → `SoftRasterizer`
3. **Export (dump) the original 3D textures** into an empty folder:
   - **Windows (PowerShell):**
     ```powershell
     mkdir C:\desmume\dumps
     $env:NDS_TEXTURE_DUMP = "C:\desmume\dumps"
     .\DeSmuME-VS2022-x64-Release.exe
     ```
   - **Linux (Terminal):**
     ```sh
     mkdir -p ~/desmume-dumps
     NDS_TEXTURE_DUMP="$HOME/desmume-dumps" ./gtk/desmume
     ```
   - **macOS (`DeSmuME.app`, `1.2.0-rc1`):**
     ```sh
     mkdir -p ~/desmume-dumps
     NDS_TEXTURE_DUMP="$HOME/desmume-dumps" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME
     ```
   Play the scene you want to capture, then close DeSmuME.
4. **Edit or replace the PNGs — keep the exact filenames!**
   Each file is named `WIDTHxHEIGHT-<hash>.png` (for example `32x32-94b7947d1e...png`, where `32x32` is the **original DS size**). Open any PNG in Photoshop, GIMP, Krita, Aseprite, etc., redraw or upscale it uniformly by **`2×`, `4×`, `8×`, `16×`, or `32×`** (max `4096×4096`), and save it into a **separate** pack folder with the **exact same filename**.
5. **Play with your texture pack** (restart DeSmuME after editing files):
   - **Windows (PowerShell):**
     ```powershell
     Remove-Item Env:NDS_TEXTURE_DUMP -ErrorAction SilentlyContinue
     $env:NDS_TEXTURE_PACK = "C:\desmume\my-pack"
     .\DeSmuME-VS2022-x64-Release.exe
     ```
   - **Linux (Terminal):**
     ```sh
     NDS_TEXTURE_PACK="$HOME/desmume-my-pack" ./gtk/desmume
     ```
   - **macOS (`DeSmuME.app`, `1.2.0-rc1`):**
     ```sh
     NDS_TEXTURE_PACK="$HOME/desmume-my-pack" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME
     ```
   Leave both variables unset to run with normal stock DS graphics.

## For developers

The portable loader uses DeSmuME’s bundled `libretro-common` (`rpng`, `rhash`, `file_path`, `retro_stat`) and `zlib` — **no `libpng` or `GLib` dependency required.** Meson builds enable it with `-Dtexture-packs=true` (off by default); Windows Visual Studio 2019/2022 builds enable `NDS_TEXTURE_PACKS` by default via `desmume.props`. On `1.1.1`, macOS Cocoa Xcode builds do not expose this option yet (it is enabled by default in `1.2.0-rc1`).

- **Player guide, troubleshooting & full source-build / test instructions:** [TEXTURE_PACKS.md](TEXTURE_PACKS.md) (jump to [Building from source & developer reference](TEXTURE_PACKS.md#building-from-source--developer-reference))
- **Release history:** [CHANGELOG.md](CHANGELOG.md)
- **Prebuilt downloads:** [Releases](https://github.com/foxxmkds/desmume-widescreen/releases) (each release says how its files were built)

## Notes & license

Texture packs operate only on decoded 3D textures — your game file, 2D screen graphics, and gameplay stay intact. This repository contains only emulator source code and a synthetic loader test; supply your own game dumps and artwork, and keep captured game textures private.

WiDeScreen has its own [release numbering](CHANGELOG.md). The emulator still reports its core version separately for movie and save-state compatibility. Based on [DeSmuME](https://github.com/TASEmulators/desmume). See [license.txt](license.txt) and the notices in individual source files.
