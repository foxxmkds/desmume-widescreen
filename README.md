# DeSmuME WiDeScreen · upstream integration

**Experimental branch.** This integrates [TASEmulators/desmume at b549f71b](https://github.com/TASEmulators/desmume/commit/b549f71b83287f265b6d74b9e77ef5d98a617190) with the [1.1.0 release](https://github.com/foxxmkds/desmume-widescreen/tree/1.1.0). The core here is 0.9.14. Windows display, rotation, touch mapping, OpenGL overlay and AVI recording still need testing on Windows.

This fork of [mkdasher’s WiDeScreen Edition](https://github.com/mkdasher/desmume-widescreen/tree/1.0.0) adds optional PNG texture packs to DeSmuME’s software 3D renderer. It keeps mkdasher’s widescreen and Lua recording changes.

## Try texture packs

[Build the renderer and load your own pack](TEXTURE_PACKS.md). The Meson option `-Dtexture-packs=true` enables the feature for the POSIX and interface projects. It is off by default. Windows and Cocoa project files do not enable it.

1. Set `NDS_TEXTURE_DUMP` to an empty local directory and play the scene you want to inspect.
2. Create your own higher-resolution images and keep each original filename.
3. Restart with `NDS_TEXTURE_PACK` pointing to the replacement directory. Use the software renderer.

The pack operates on decoded 3D textures. It leaves the game file and 2D screen graphics alone. This repository provides renderer code and a synthetic test. Supply your own game and artwork. Please keep game dumps and captures private.

## Releases

WiDeScreen has its own [release numbering](CHANGELOG.md). The emulator still reports its core version separately for movie and save-state compatibility.

Based on [DeSmuME](https://github.com/TASEmulators/desmume). See [license.txt](license.txt) and the notices in individual source files.
