# DeSmuME WiDeScreen 1.2.0-rc1 (upstream 0.9.14 integration)

**Experimental branch.** This combines [TASEmulators/desmume at `b549f71b`](https://github.com/TASEmulators/desmume/commit/b549f71b83287f265b6d74b9e77ef5d98a617190) (DeSmuME `0.9.14` core) with WiDeScreen `1.1.1`'s portable software texture pack loader (zero `libpng`/`GLib` dependencies) and Windows VS2022 support.

Windows display scaling, rotation, touch mapping, OpenGL overlay and AVI recording still need native Windows testing before a `1.2.0` release.

## Draw and record HD Lua overlays

[Try the vector drawing API](LUA_HUD.md) on Windows or opt into the GTK3 Lua host on Linux. Draw paths, gradients, lines and rounded controls at the framebuffer resolution. The guide includes a portable example and recording settings.

## Try texture packs

[Build the renderer and load your own pack](TEXTURE_PACKS.md). The portable loader uses DeSmuME's bundled `libretro-common` PNG/SHA-256 helpers and `zlib` (no `libpng` or `GLib` required). Meson builds enable it with `-Dtexture-packs=true` (off by default); Windows Visual Studio 2019/2022 builds enable `NDS_TEXTURE_PACKS` by default via `desmume.props`; macOS Cocoa builds (`DeSmuME (Latest).xcodeproj` / `DeSmuME.app`) also enable `NDS_TEXTURE_PACKS` by default.

1. Set `NDS_TEXTURE_DUMP` to an empty local directory and play the scene you want to inspect.
2. Create your own higher-resolution images and keep each original filename.
3. Restart with `NDS_TEXTURE_PACK` pointing to the replacement directory. Use the software renderer.

The pack operates on decoded 3D textures. It leaves the game file and 2D screen graphics alone. This repository provides renderer code and a synthetic test. Supply your own game and artwork. Please keep game dumps and captures private.

## Releases

WiDeScreen has its own [release numbering](CHANGELOG.md). The emulator still reports its core version separately for movie and save-state compatibility (`0.9.14` on this branch).

Based on [DeSmuME](https://github.com/TASEmulators/desmume). See [license.txt](license.txt) and the notices in individual source files.
