# Texture packs for the software renderer

This extension lets the software rasterizer export decoded 3D textures and load higher-resolution replacements. It leaves the game image, texture coordinates and emulated texture memory intact. It does not replace 2D screen graphics or change the output resolution.

The portable implementation uses DeSmuME's bundled `libretro-common` (`rpng`, `rhash`, `file_path`, `retro_stat`) and `zlib`. **No `libpng` or `GLib` dependency is required.**

## Build

Start from the root of this WiDeScreen checkout.

### Linux (CLI and GTK)

Install the standard POSIX build dependencies (`meson`, `ninja-build`, `pkg-config`, `libsdl2-dev`, `libglib2.0-dev`, `libpcap-dev`, `zlib1g-dev`, and `libgtk-3-dev` for GTK). Texture packs are off by default in Meson.

~~~sh
meson setup build-textures desmume/src/frontend/posix \
  -Dfrontend-gtk=true -Dfrontend-cli=true -Dtexture-packs=true
ninja -C build-textures
~~~

### macOS (Cocoa app and shared library)

The Cocoa Xcode project (`desmume/src/frontend/cocoa/DeSmuME (Latest).xcodeproj`) enables `NDS_TEXTURE_PACKS` by default for `DeSmuME.app`. Launch the app from Terminal to pass the environment variables:

~~~sh
NDS_TEXTURE_PACK="$PWD/pack" /Applications/DeSmuME.app/Contents/MacOS/DeSmuME
~~~

To build the shared library (`libdesmume.dylib`) with Meson instead, install `meson`, `ninja`, `pkgconf`, `sdl2` and `glib`, then build from the repository root with Apple Clang:

~~~sh
meson setup build-interface desmume/src/frontend/interface -Dtexture-packs=true
ninja -C build-interface
~~~

A host application must load `build-interface/libdesmume.dylib` and select the software renderer.

### Windows (Visual Studio 2019 / 2022)

`DeSmuME.vcxproj` and `DeSmuME_Interface.vcxproj` enable `NDS_TEXTURE_PACKS` by default via `desmume.props` (using the bundled `libretro-common` and `zlib128` sources). Override `/p:NDS_TEXTURE_PACKS=false` to build without texture pack support.

~~~bat
msbuild desmume\src\frontend\windows\DeSmuME.sln /p:configuration="Release" /p:platform=x64
msbuild desmume\src\frontend\interface\windows\DeSmuME_Interface.vcxproj /p:configuration="Release Fastbuild" /p:Platform=x64
~~~

## Standalone loader test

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

## Use

Use an existing **absolute** directory for each environment variable and choose software rendering in the frontend.

### Linux / macOS

~~~sh
mkdir -p private-captures
NDS_TEXTURE_DUMP="$PWD/private-captures" \
  ./build-textures/cli/desmume-cli --3d-engine=1 "/path/to/game.nds"
~~~

After creating your replacement PNGs in a separate folder (keeping each original filename):

~~~sh
NDS_TEXTURE_PACK="$PWD/pack" \
  ./build-textures/cli/desmume-cli --3d-engine=1 "/path/to/game.nds"
~~~

### Windows (PowerShell)

~~~powershell
$env:NDS_TEXTURE_DUMP = "C:\path\to\private-captures"
.\DeSmuME-VS2022-x64-Release.exe

# Later, to play with replacements:
Remove-Item Env:NDS_TEXTURE_DUMP
$env:NDS_TEXTURE_PACK = "C:\path\to\pack"
.\DeSmuME-VS2022-x64-Release.exe
~~~

In DeSmuME's 3D settings, select **SoftRasterizer**. Capture mode creates files exclusively and never overwrites existing names. A loaded match prints its key and scale to stderr. Restart to pick up changes. Leave both variables unset for standard rendering. OpenGL rendering bypasses this feature.

## Format and limits

A key has the form `WIDTHxHEIGHT-SHA256.png`. Dimensions describe the original sheet. The lowercase digest covers the palette-expanded, row-major RGBA8 bytes before filtering. The filename stays fixed when an artist edits the replacement. Different palettes can select different replacements. Two surfaces sharing a key receive the same image.

Replacement pixels use a separate 256 MiB budget for resident decoded sheets (and PNG files larger than 64 MiB are skipped). Scale each axis by 2, 4, 8, 16 or 32, up to 4096 pixels per axis. Preserve transparent cutouts and the layout of shared sheets. A missing, malformed, invalid or over-budget sheet falls back to stock rendering. Upscaled opaque areas use bilinear filtering while preserving transparent edges.

This implementation targets little-endian systems (Windows, Linux, macOS). The loader assumes serialized texture preparation and cache eviction, as in this software renderer. It does not include replay instrumentation, a HUD, lighting passes, camera changes or assets.
