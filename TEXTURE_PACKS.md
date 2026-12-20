# Texture Packs Guide

Replace 3D textures in DeSmuME WiDeScreen with your own higher-resolution PNGs — without modifying your game file or touching 2D screen graphics, texture coordinates, emulated texture memory, or save states.

![How a DeSmuME texture pack works](docs/texture-pack-example.png)

---

## Player & artist guide

### 1. Set DeSmuME to `SoftRasterizer`

Texture packs run inside DeSmuME’s software 3D renderer (**SoftRasterizer**). It is usually the default already, but if you switched to OpenGL, change it back:

| Platform | Menu path |
| --- | --- |
| **Windows** | `Config` → `3D Settings` → **3D Rendering Engine** → `SoftRasterizer` → `OK` |
| **Linux (GTK)** | `Config` → `Graphics settings` → `SoftRasterizer` |
| **Linux (CLI)** | Pass `--3d-engine=1` when launching `desmume-cli` |
| **macOS (`DeSmuME.app`, `1.2.0-rc1`)** | `Emulation` → `Show 3D Rendering Settings...` → **3D Rendering Engine** → `SoftRasterizer` |

> OpenGL rendering bypasses texture packs.

### 2. Dump and load a texture pack

Both `NDS_TEXTURE_DUMP` and `NDS_TEXTURE_PACK` must point to an **existing full (absolute) folder path**.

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

#### macOS

On `1.1.1`, macOS texture pack support ships in the `libdesmume.dylib` shared library (see [macOS (shared library)](#macos-shared-library) below). For the ready-to-run **`DeSmuME.app`** desktop app with built-in texture packs, download the [`1.2.0-rc1` pre-release](https://github.com/foxxmkds/desmume-widescreen/releases/tag/1.2.0-rc1) and launch it from Terminal:

```sh
mkdir -p ~/desmume-dumps
NDS_TEXTURE_DUMP="$HOME/desmume-dumps" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME

NDS_TEXTURE_PACK="$HOME/desmume-my-pack" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME
```

To play with normal stock DS graphics again, launch DeSmuME normally with neither variable set.

### 3. Filename and image rules

Every dumped PNG uses the pattern **`WIDTHxHEIGHT-SHA256.png`**:

- **`WIDTHxHEIGHT`** is the **original DS texture size** (for example `32x32`), *not* the size of your replacement image.
- **`SHA256`** is a unique lowercase digest computed from the texture’s original palette-expanded, row-major RGBA8 bytes before filtering.
- **Do not rename the file** when you edit or upscale it.

| Rule | Limit / behavior |
| --- | --- |
| Allowed scales | Uniform **`2×`, `4×`, `8×`, `16×`, or `32×`** on both width and height |
| Max image size | **`4096 × 4096` px** (and **`64 MiB`** max PNG file size) |
| Total memory budget | **`256 MiB`** across resident decoded replacements |
| Transparency | Keep transparent cutouts and the exact layout of shared texture sheets |
| Filtering | Upscaled opaque areas use bilinear filtering while preserving transparent edges |
| Missing or invalid file | Safely falls back to stock rendering |

Different palettes can select different replacements. Two surfaces sharing a key receive the same image. Capture mode creates files exclusively and never overwrites existing names.

### 4. Troubleshooting

- **Nothing dumps or loads:** Double-check that DeSmuME is set to **SoftRasterizer** (not OpenGL) and that the folder already exists and uses a **full path** (`C:\...`, `/Users/...`, `/home/...`).
- **Edited PNG doesn't update in-game:** Close and restart DeSmuME — texture packs are loaded when the texture is first prepared, not live-reloaded.
- **One texture stays low-res:** Check stderr/terminal output for `[texture-pack] skipping <filename> (<reason>)` to see whether size, scale, format, or memory budget caused it to fall back. Loaded matches print `[texture-pack] loaded <filename> at <N>x`.

---

## Building from source & developer reference

The portable implementation uses DeSmuME’s bundled `libretro-common` (`rpng`, `rhash`, `file_path`, `retro_stat`) and `zlib`. **No `libpng` or `GLib` dependency is required.**

Start from the root of this WiDeScreen checkout.

### Linux (CLI and GTK)

Install the standard POSIX build dependencies (`meson`, `ninja-build`, `pkg-config`, `libsdl2-dev`, `libglib2.0-dev`, `libpcap-dev`, `zlib1g-dev`, and `libgtk-3-dev` for GTK). Texture packs are off by default in Meson.

~~~sh
meson setup build-textures desmume/src/frontend/posix \
  -Dfrontend-gtk=true -Dfrontend-cli=true -Dtexture-packs=true
ninja -C build-textures
~~~

### macOS (shared library)

Install `meson`, `ninja`, `pkgconf`, `sdl2` and `glib`. Build from the repository root with Apple Clang.

~~~sh
meson setup build-interface desmume/src/frontend/interface -Dtexture-packs=true
ninja -C build-interface
~~~

This produces `build-interface/libdesmume.dylib`. A host application must load this library and select the software renderer. On `1.1.1`, the native Cocoa Xcode project does not expose this option yet (it is enabled by default in the [`1.2.0-rc1` pre-release](https://github.com/foxxmkds/desmume-widescreen/releases/tag/1.2.0-rc1) on `feature/desmume-upstream-0.9.14`).

### Windows (Visual Studio 2019 / 2022)

`DeSmuME.vcxproj` and `DeSmuME_Interface.vcxproj` enable `NDS_TEXTURE_PACKS` by default via `desmume.props` (using the bundled `libretro-common` and `zlib128` sources). Override `/p:NDS_TEXTURE_PACKS=false` to build without texture pack support.

~~~bat
msbuild desmume\src\frontend\windows\DeSmuME.sln /p:configuration="Release" /p:platform=x64
msbuild desmume\src\frontend\interface\windows\DeSmuME_Interface.vcxproj /p:configuration="Release Fastbuild" /p:Platform=x64
~~~

### Standalone loader test

Run the synthetic PNG loader test on macOS or Linux without a game, `libpng`, or `GLib`. The test deliberately reports skipped replacements for invalid size, malformed data, corrupt zlib payload and budget exhaustion before the success message.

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

### Format, limits & implementation notes

- A key has the form `WIDTHxHEIGHT-SHA256.png`. Dimensions describe the original sheet. The lowercase digest covers the palette-expanded, row-major RGBA8 bytes before filtering. The filename stays fixed when an artist edits the replacement.
- Replacement pixels use a separate 256 MiB budget for resident decoded sheets (and PNG files larger than 64 MiB are skipped). Scale each axis by 2, 4, 8, 16 or 32, up to 4096 pixels per axis.
- This implementation targets little-endian systems (Windows, Linux, macOS). The loader assumes serialized texture preparation and cache eviction, as in this software renderer.
- It does not include replay instrumentation, a HUD, lighting passes, camera changes or assets.
