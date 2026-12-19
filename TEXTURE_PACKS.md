# Texture packs for the software renderer

This extension lets the software rasterizer export decoded 3D textures and load higher-resolution replacements. It leaves the game image, texture coordinates and emulated texture memory intact. It does not replace 2D screen graphics or change the output resolution. The feature is off by default.

## Build

Start from the root of this WiDeScreen checkout. Use the existing POSIX build dependencies, including SDL2, X11, GLib, pcap and zlib, plus libpng 1.6 with simplified I/O, pkg-config, Meson and Ninja. For the Linux CLI, run the following.

~~~sh
meson setup build-textures desmume/src/frontend/posix \
  -Dfrontend-gtk=false -Dfrontend-cli=true -Dtexture-packs=true
ninja -C build-textures
~~~

For the shared library on macOS, install Meson, Ninja, pkg-config, SDL2, GLib and libpng. Build from the repository root with Apple Clang.

~~~sh
meson setup build-interface desmume/src/frontend/interface -Dtexture-packs=true
ninja -C build-interface
~~~

This produces `build-interface/libdesmume.dylib`. A host application must load this library and select the software renderer. Set the environment variables below before starting the host.

A custom POSIX recorder can define NDS_TEXTURE_PACKS for **all** C++ compilation units and link GLib and libpng. Rebuild from clean sources when toggling the option. The native Windows and Cocoa project files have no build switch for this feature.

To test the PNG loader on macOS or Linux without a game or an emulator build, run these commands. The test deliberately reports three skipped replacements before the success message.

~~~sh
c++ -std=c++14 tools/test_texture_pack.cpp -o test-texture-pack \
  $(pkg-config --cflags --libs glib-2.0 libpng)
./test-texture-pack
~~~

## Use

Run from the root of the checkout. Use an existing **absolute** directory for each variable. Set the path to your own local game in place of the example. Choose software rendering in the frontend.

~~~sh
mkdir -p private-captures
NDS_TEXTURE_DUMP="$PWD/private-captures" \
  ./build-textures/cli/desmume-cli --3d-engine=1 "/path/to/game.nds"
~~~

Enter the scene you want, then close the emulator. Only textures encountered during play are captured. Keep this directory private. Capture mode creates files exclusively and skips existing names.

Create a separate pack directory with the replacement PNGs. For each file keep the entire original filename. Use the same aspect ratio and scale each axis by 2, 4, 8, 16 or 32, up to 4096 pixels per axis. Preserve transparent cutouts and the layout of shared sheets.

~~~sh
NDS_TEXTURE_PACK="$PWD/pack" \
  ./build-textures/cli/desmume-cli --3d-engine=1 "/path/to/game.nds"
~~~

A loaded match prints its key and scale to stderr. Restart to pick up changes. Leave both variables unset for standard rendering. OpenGL rendering bypasses this feature.

## Format and limits

A key has the form WIDTHxHEIGHT-SHA256.png. Dimensions describe the original sheet. The lowercase digest covers the palette-expanded, row-major RGBA8 bytes before filtering. The filename stays fixed when an artist edits the replacement. Different palettes can select different replacements. Two surfaces sharing a key receive the same image.

Replacement pixels use a separate 256 MiB budget for resident decoded sheets. A missing, invalid or over-budget sheet falls back to stock rendering. Budget availability is checked again on a subsequent texture load. Upscaled opaque areas use bilinear filtering. The sampler preserves the stock wrap rules and avoids blending across transparent edges.

The desktop integration targets little-endian POSIX systems. The loader assumes serialized texture preparation and cache eviction, as in this software renderer. This is a focused extraction of texture support. It does not include replay instrumentation, a HUD, lighting passes, camera changes or assets.
