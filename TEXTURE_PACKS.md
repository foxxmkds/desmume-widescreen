# Texture Packs Guide

Replace 3D textures in DeSmuME WiDeScreen with your own higher-resolution PNGs — without modifying your game file or touching 2D HUD graphics, gameplay, or save states.

![How a DeSmuME texture pack works](docs/texture-pack-example.png)

---

## Player & artist guide

### 1. Set DeSmuME to `SoftRasterizer`

Texture packs run inside DeSmuME's software 3D renderer (**SoftRasterizer**). It is usually the default already, but if you switched to OpenGL, change it back:

| Platform | Menu path |
| --- | --- |
| **Windows** | `Config` → `3D Settings` → **3D Rendering Engine** → `SoftRasterizer` → `OK` |
| **macOS (`DeSmuME.app`)** | `Emulation` → `Show 3D Rendering Settings...` → **3D Rendering Engine** → `SoftRasterizer` |
| **Linux (GTK)** | `Config` → `Graphics settings` → `SoftRasterizer` |
| **Linux (CLI)** | Pass `--3d-engine=1` when launching `desmume-cli` |

> OpenGL rendering ignores texture packs.

### 2. Dump and load a texture pack

#### In the app

Open **HD Texture Packs…** from **Emulation** on macOS or **Config** on Windows and Linux GTK 3. The downloads include this window since 1.2.0-rc2.

![The HD Texture Packs window on a Mac: statistics at the top, then a checkbox and a folder for the pack and another pair for captured textures](docs/texture-pack-window.webp)

1. To load artwork, extract the ZIP first. Choose the directory that directly contains the replacement PNGs under **Enable texture pack**.
2. To save the original RGBA textures seen during play, choose a separate empty directory under **Capture original textures**. You can create one in the folder picker. Both features can run together. The loader skips existing captures.
3. Choose **Apply / Reload** and resume emulation. The software renderer refreshes its texture cache on the next rendered frame. After editing a PNG, apply again with the same path. Cancel discards the draft.
4. To stop loading or capturing, clear the matching checkbox and apply again. Changes last until the app exits.

Reopen the panel to see the number of replacements currently resident, their memory use against the 256 MiB budget and the number of new files saved since the last reload. A pending reload waits for SoftRasterizer to render a frame. A paused game or an active OpenGL renderer can leave it pending.

#### From a terminal

These examples also work in builds without the panel. Set either or both variables to existing absolute directory paths. If you set both, use different directories. A GUI session starts with these values and can change them for that session.

#### Windows (PowerShell)

Open PowerShell in the folder containing `DeSmuME-VS2022-x64-Release.exe`:

```powershell
# Step 1: Dump original 3D textures from the scene you play
mkdir C:\desmume\dumps
$env:NDS_TEXTURE_DUMP = "C:\desmume\dumps"
.\DeSmuME-VS2022-x64-Release.exe

# Step 2: After saving your edited PNGs into C:\desmume\my-pack
Remove-Item Env:NDS_TEXTURE_DUMP -ErrorAction SilentlyContinue
$env:NDS_TEXTURE_PACK = "C:\desmume\my-pack"
.\DeSmuME-VS2022-x64-Release.exe
```

#### macOS (`DeSmuME.app` in Terminal)

```sh
# Step 1: Dump original 3D textures
mkdir -p ~/desmume-dumps
NDS_TEXTURE_DUMP="$HOME/desmume-dumps" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME

# Step 2: Load your replacement PNGs
NDS_TEXTURE_PACK="$HOME/desmume-my-pack" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME
```

*(If `DeSmuME.app` is in a different folder, replace `/Applications/DeSmuME.app` with its path. On first launch of an unsigned download, macOS may ask you to allow it in System Settings → Privacy & Security or remove quarantine with `xattr -dr com.apple.quarantine /Applications/DeSmuME.app`.)*

#### Linux (GTK or CLI)

```sh
# Step 1: Dump original 3D textures
mkdir -p ~/desmume-dumps
NDS_TEXTURE_DUMP="$HOME/desmume-dumps" ./gtk/desmume
# (or with CLI: NDS_TEXTURE_DUMP="$HOME/desmume-dumps" ./cli/desmume-cli --3d-engine=1 "/path/to/game.nds")

# Step 2: Load your replacement PNGs
NDS_TEXTURE_PACK="$HOME/desmume-my-pack" ./gtk/desmume
# (or with CLI: NDS_TEXTURE_PACK="$HOME/desmume-my-pack" ./cli/desmume-cli --3d-engine=1 "/path/to/game.nds")
```

To play with normal stock DS graphics again, simply launch DeSmuME normally with neither variable set.

### 3. Filename and image rules

Every dumped PNG uses the pattern **`WIDTHxHEIGHT-SHA256.png`**:

- **`WIDTHxHEIGHT`** is the **original DS texture size** (for example `32x32`), *not* the size of your replacement image.
- **`SHA256`** is a unique lowercase ID computed from the texture's original palette-expanded pixels.
- **Do not rename the file** when you edit or upscale it.

| Rule | Limit / behavior |
| --- | --- |
| Allowed scales | Uniform **`2×`, `4×`, `8×`, `16×`, or `32×`** on both width and height |
| Max image size | **`4096 × 4096` px** (and **`64 MiB`** max PNG file size) |
| Total memory budget | **`256 MiB`** across resident decoded replacements |
| Transparency | Keep transparent cutouts and the exact layout of shared texture sheets |
| Filtering | Opaque upscaled areas use bilinear filtering while keeping transparent edges crisp |
| Missing or invalid file | Safely falls back to the original DS texture |

Different palettes produce different hashes, so palette variants can have separate replacements. Two surfaces that share the same texture sheet and palette share the same file. Capture mode never overwrites existing files in your dump folder.

### 4. Troubleshooting

- **Nothing dumps or loads:** Double-check that DeSmuME is set to **SoftRasterizer** (not OpenGL) and that the folder already exists and uses a **full path** (`C:\...`, `/Users/...`, `/home/...`).
- **Edited PNG doesn't update in-game:** Use **Apply / Reload** and resume play. On builds without the panel, restart DeSmuME.
- **One texture stays low-res:** Check the terminal/stderr output for `[texture-pack] skipping <filename> (<reason>)` to see whether the size, scale, format, or memory budget caused it to fall back. Loaded textures print `[texture-pack] loaded <filename> at <N>x`.

---

## Building from source & developer reference

The portable loader uses DeSmuME's bundled `libretro-common` (`rpng`, `rhash`, `file_path`, `retro_stat`) and `zlib`. **No `libpng` or `GLib` dependency is required.**

### Linux (CLI and GTK)

Install the standard POSIX build dependencies (`meson`, `ninja-build`, `pkg-config`, `libsdl2-dev`, `libglib2.0-dev`, `libpcap-dev`, `zlib1g-dev`, and `libgtk-3-dev` for GTK). Texture packs are off by default in Meson.

~~~sh
meson setup build-textures desmume/src/frontend/posix --buildtype=release -Db_ndebug=true \
  -Dfrontend-gtk=true -Dfrontend-cli=true -Dtexture-packs=true
ninja -C build-textures
~~~

### macOS (Cocoa app and shared library)

The Cocoa Xcode project (`desmume/src/frontend/cocoa/DeSmuME (Latest).xcodeproj`) enables `NDS_TEXTURE_PACKS` by default for `DeSmuME.app` (Universal `x86_64` / `x86_64h` / `arm64`).

To build the shared library (`libdesmume.dylib`) with Meson instead, install `meson`, `ninja`, `pkgconf`, `sdl2` and `glib`, then build from the repository root with Apple Clang:

~~~sh
meson setup build-interface desmume/src/frontend/interface --buildtype=release -Db_ndebug=true -Dtexture-packs=true
ninja -C build-interface
~~~

A host application must load `build-interface/libdesmume.dylib` and select the software renderer.

### Windows (Visual Studio 2019 / 2022)

`DeSmuME.vcxproj` and `DeSmuME_Interface.vcxproj` enable `NDS_TEXTURE_PACKS` by default via `desmume.props` (using the bundled `libretro-common` and `zlib128` sources). Override `/p:NDS_TEXTURE_PACKS=false` to build without texture pack support.

~~~bat
msbuild desmume\src\frontend\windows\DeSmuME.sln /p:configuration="Release" /p:platform=x64
msbuild desmume\src\frontend\interface\windows\DeSmuME_Interface.vcxproj /p:configuration="Release Fastbuild" /p:Platform=x64
~~~

### Standalone loader test

Run the synthetic PNG loader test on macOS or Linux without a game, `libpng`, or `GLib`. The test deliberately prints skipped-replacement messages for invalid size, malformed data, corrupt zlib payload, and budget exhaustion before the success line.

~~~sh
mkdir -p /tmp/tp-test
cc -std=gnu11 -DHAVE_ZLIB -DHAVE_ZLIB_DEFLATE -Idesmume/src/libretro-common/include -c \
  desmume/src/libretro-common/file/archive_file.c \
  desmume/src/libretro-common/file/archive_file_zlib.c \
  desmume/src/libretro-common/file/file_path.c \
  desmume/src/libretro-common/file/retro_stat.c \
  desmume/src/libretro-common/formats/png/rpng.c \
  desmume/src/libretro-common/formats/png/rpng_encode.c \
  desmume/src/libretro-common/hash/rhash.c \
  desmume/src/libretro-common/streams/file_stream.c \
  desmume/src/libretro-common/lists/string_list.c \
  desmume/src/libretro-common/compat/compat_posix_string.c \
  desmume/src/libretro-common/compat/compat_strl.c \
  desmume/src/libretro-common/encodings/encoding_utf.c
c++ -std=c++14 -DHAVE_ZLIB -DHAVE_ZLIB_DEFLATE -Idesmume/src/libretro-common/include \
  tools/test_texture_pack.cpp ./*.o -lz -o /tmp/tp-test/test-texture-pack
/tmp/tp-test/test-texture-pack
rm -rf ./*.o /tmp/tp-test
~~~

### Implementation notes

- Targets little-endian systems (Windows, Linux, macOS).
- SHA-256 covers the palette-expanded, row-major RGBA8 bytes before filtering.
- Assumes serialized texture preparation and cache eviction, as in this software renderer.
- Does not include replay instrumentation, a HUD, lighting passes, camera changes, or game assets.
