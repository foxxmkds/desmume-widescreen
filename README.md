# DeSmuME WiDeScreen 1.2.0-rc1 (upstream 0.9.14 integration)

> **Pre-release candidate:** Combines [TASEmulators/desmume at `b549f71b`](https://github.com/TASEmulators/desmume/commit/b549f71b83287f265b6d74b9e77ef5d98a617190) (DeSmuME `0.9.14`, 713 commits ahead of mkdasher `1.0.0`) with **WiDeScreen `1.1.1`'s** built-in PNG texture pack support for Windows, macOS (`DeSmuME.app`), and Linux.
>
> Ready-to-run downloads are on the [Releases page](https://github.com/foxxmkds/desmume-widescreen/releases). Windows display scaling, rotation, touch mapping, OpenGL overlay, and AVI recording still need interactive testing on Windows before the final `1.2.0` release.

## Use an unpacked texture pack in this branch

Build with texture packs enabled and select **SoftRasterizer**. Open **HD Texture Packs…** under **Emulation** on macOS, or under **Config** on Windows and Linux GTK 3. Choose the folder containing the PNGs and click **Apply / Reload**. Resume the game to see changes. To remove the pack, uncheck **Enable texture pack** and apply again.

These controls are new on this branch. See [the guide](TEXTURE_PACKS.md) for capture, live statistics and the terminal workflow for older builds and the CLI.

## Terminal workflow for existing releases

![How a DeSmuME texture pack works](docs/texture-pack-example.png)

1. **Download DeSmuME WiDeScreen** for your system from [Releases](https://github.com/foxxmkds/desmume-widescreen/releases) (`win-x64`, `macos-universal`, or `linux-x64`) and unzip it.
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
- **Prebuilt downloads:** [Releases](https://github.com/foxxmkds/desmume-widescreen/releases) (all binaries are built from the public GitHub Actions workflows linked on each release)

## Notes & license

Texture packs only replace decoded 3D textures — your game file, 2D HUD graphics, and gameplay physics are untouched. This repository contains only emulator source code and a synthetic loader test; supply your own game dumps and artwork, and keep captured game textures private.

WiDeScreen uses its own [release numbering](CHANGELOG.md) while keeping DeSmuME's core version (`0.9.14` on this branch) separate for movie and save-state compatibility. Based on [DeSmuME](https://github.com/TASEmulators/desmume). See [license.txt](license.txt) and notices in individual source files.
