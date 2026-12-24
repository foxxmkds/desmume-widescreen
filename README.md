# DeSmuME WiDeScreen 1.2.0-rc2 (upstream 0.9.14 integration)

> **Pre-release candidate:** Combines [TASEmulators/desmume at `b549f71b`](https://github.com/TASEmulators/desmume/commit/b549f71b83287f265b6d74b9e77ef5d98a617190) (DeSmuME `0.9.14`, 713 commits ahead of mkdasher `1.0.0`) with **WiDeScreen `1.1.1`'s** built-in PNG texture pack support for Windows, macOS (`DeSmuME.app`), and Linux. New in `1.2.0-rc2`: choose a texture pack in a window instead of a terminal.
>
> Ready-to-run downloads are on the [Releases page](https://github.com/foxxmkds/desmume-widescreen/releases). Windows display scaling, rotation, touch mapping, OpenGL overlay, and AVI recording still need interactive testing on Windows before the final `1.2.0` release.

## Quick start: play with a texture pack

1. **Download DeSmuME WiDeScreen** for your system from [Releases](https://github.com/foxxmkds/desmume-widescreen/releases): the file that starts with `desmume-widescreen` and ends with `win-x64.zip`, `macos-universal.zip` or `linux-x64.zip`. Unzip it. The Mac version needs macOS 12 or newer, the Linux version Ubuntu 24.04 or a similarly new system. On a Mac, move DeSmuME to your Applications folder.
2. **Unzip the texture pack** into a folder of its own. The PNG files must lie directly in that folder.
3. Start DeSmuME. On Linux, that is `desmume` in the `gtk` folder. Open **HD Texture Packs**. It is in the **Config** menu on Windows and Linux, and in the **Emulation** menu on macOS.
4. Tick **Enable texture pack**, choose the folder and select **Apply / Reload**. If the game is paused, resume it.

![The HD Texture Packs window on a Mac: statistics at the top, then a checkbox and a folder for the pack and another pair for captured textures](docs/texture-pack-window.webp)

DeSmuME doesn't start? [This guide](https://github.com/foxxmkds/nds-texture-studio/blob/main/docs/load-a-pack.md#if-it-doesnt-start) covers the most common reasons.

Nothing changes? Packs only work with the **SoftRasterizer** renderer, which is usually already set. [The guide](TEXTURE_PACKS.md) shows where to find that setting. DeSmuME forgets the pack when you close it, so turn it on again after each start.

To make a pack from your own game, you can use [NDS Texture Studio](https://foxxmkds.github.io/nds-texture-studio/) in your browser. Or save the original textures with **Capture original textures** in the same window and edit them.

## Use a terminal instead

The command line version has no menus, and versions before 1.2.0-rc2 don't have the window. There, set the folders in a terminal. This also works in the current version.

![How a DeSmuME texture pack works](docs/texture-pack-example.png)

1. **Download DeSmuME WiDeScreen** as described above and unzip it.
2. **Make sure DeSmuME is using the `SoftRasterizer` 3D renderer** *(usually already the default — OpenGL ignores texture packs)*:
   - **Windows:** `Config` → `3D Settings` → **3D Rendering Engine** → `SoftRasterizer` → `OK`
   - **macOS (`DeSmuME.app`):** `Emulation` → `Show 3D Rendering Settings...` → **3D Rendering Engine** → `SoftRasterizer`
   - **Linux (GTK):** `Config` → `Graphics settings` → `SoftRasterizer` *(or pass `--3d-engine=1` to `desmume-cli`)*
3. **Export (dump) the original 3D textures** into an empty folder:
   - **Windows (PowerShell):**
     ```powershell
     mkdir C:\desmume\dumps
     $env:NDS_TEXTURE_DUMP = "C:\desmume\dumps"
     .\DeSmuME-VS2022-x64-Release.exe
     ```
   - **macOS (`DeSmuME.app` in Terminal):**
     ```sh
     mkdir -p ~/desmume-dumps
     NDS_TEXTURE_DUMP="$HOME/desmume-dumps" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME
     ```
   - **Linux (Terminal):**
     ```sh
     mkdir -p ~/desmume-dumps
     NDS_TEXTURE_DUMP="$HOME/desmume-dumps" ./gtk/desmume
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
   - **macOS (`DeSmuME.app` in Terminal):**
     ```sh
     NDS_TEXTURE_PACK="$HOME/desmume-my-pack" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME
     ```
   - **Linux (Terminal):**
     ```sh
     NDS_TEXTURE_PACK="$HOME/desmume-my-pack" ./gtk/desmume
     ```
   Leave both variables unset to run with normal stock DS graphics.

## More docs & links

- **Full guide, troubleshooting & building from source:** [TEXTURE_PACKS.md](TEXTURE_PACKS.md)
- **Release history:** [CHANGELOG.md](CHANGELOG.md)
- **Prebuilt downloads:** [Releases](https://github.com/foxxmkds/desmume-widescreen/releases) (each release says how its files were built)

## Notes & license

Texture packs only replace decoded 3D textures — your game file, 2D HUD graphics, and gameplay physics are untouched. This repository contains only emulator source code and a synthetic loader test; supply your own game dumps and artwork, and keep captured game textures private.

WiDeScreen uses its own [release numbering](CHANGELOG.md) while keeping DeSmuME's core version (`0.9.14` on this branch) separate for movie and save-state compatibility. Based on [DeSmuME](https://github.com/TASEmulators/desmume). See [license.txt](license.txt) and notices in individual source files.
