# WiDeScreen releases

## Unreleased

- Linux programs and all Meson libraries are now optimized builds. The earlier ones were debug builds and ran much slower.
- Linux and the Meson libraries can open compressed save states from Windows and macOS, and `.nds.gz` games. Save states made there are now compressed too, so 1.2.0-rc2 and older Linux versions cannot open them.
- Linux: movies work again. The game now gets the keys of the movie, `desmume-cli` no longer ignores `--play-movie` and `--record-movie`, and the movie entries and **Stop recording** in the **File** menu can be used.
- Linux: the GTK 3 version no longer quits with "Unknown option" when you use a DeSmuME option, such as `--load-slot`. It still ignores `--start-paused`, `--frameskip`, `--scale`, `--horizontal`, `--jit-enable`, `--jit-size` and the `--3d-texture` options.
- Linux: starting the GTK 3 version while it already runs uses the open window. It used to open a second one, and DeSmuME then did not quit.
- Linux: a game with a colon in its file name opens from the command line.
- `--record-movie` no longer crashes DeSmuME. A movie file that is missing or cannot be created no longer does either.
- A damaged `.nds.gz` file no longer freezes DeSmuME.
- Windows: the 2xSaI, Super 2xSaI, SuperEagle and EPX filters no longer read past the end of the picture.
- Windows: the download includes `lua51.dll`, which Lua scripts need. Lua scripts work only on Windows.
- Include the licence and a link to the source code in the Windows, Linux and library downloads.

## 1.2.0-rc2

- Add an **HD Texture Packs** window for loading a pack, capturing original textures and reloading edited PNGs while the game runs. It is under **Config** on Windows and Linux GTK 3, and under **Emulation** on macOS. The choice lasts until DeSmuME is closed.
- Show how many replacements are loaded, how much of the 256 MiB they use and how many textures were captured.
- Support folder names with any characters on Windows, in the window as well as in `NDS_TEXTURE_PACK` and `NDS_TEXTURE_DUMP`.
- Open the window in automated tests on Windows and Linux.
- The Mac download now needs macOS 12 or newer. The project still targets OS X 10.12 for builds with an older Xcode.

## 1.2.0-rc1

- Integrate upstream `TASEmulators/desmume` through `b549f71b` (DeSmuME `0.9.14` core, 713 commits ahead of mkdasher `1.0.0`) with WiDeScreen `1.1.1`'s portable `libretro-common` software texture pack loader.
- Preserve subtexel fractional UV precision for replacement textures in `0.9.14`'s software rasterizer while leaving stock sampling untouched.
- Retain upstream macOS Universal (`DeSmuME.app`), Linux GTK+2/CLI, MinGW, and Windows VS2022/VS2026 CI workflows; enable `NDS_TEXTURE_PACKS` by default in macOS Cocoa `DeSmuME (Latest).xcodeproj` (`DeSmuME.app`) alongside Windows MSVC and Meson `-Dtexture-packs=true`, and run the portable loader test across Windows, Linux, and macOS.
- Keep `DESMUME_VERSION` at `0.9.14` for movie and save-state tracking. Native Windows display, rotation, touch, overlay, and AVI testing remain pending before releasing `1.2.0`.

## 1.1.1

- Replace `libpng` and `GLib` dependencies in `texture_pack.h` with DeSmuME's bundled `libretro-common` (`rpng`, `rhash`, `file_path`, `retro_stat`) and `zlib`, preserving identical `1.1.0` `WIDTHxHEIGHT-SHA256.png` keys and RGBA channel order.
- Add PNG chunk/bounds pre-validation (64 MiB cap) and fix a `rpng.c` double-free and leak on corrupt deflate streams.
- Enable Visual Studio 2022 (`v143`) builds, 64-bit MSBuild `make_scmrev.h.js` support, and `NDS_TEXTURE_PACKS` by default in `DeSmuME.vcxproj` and `DeSmuME_Interface.vcxproj`.
- Make `tools/test_texture_pack.cpp` portable across Windows, Linux and macOS with zero `libpng` or `GLib` dependencies.
- Modernize GitHub Actions CI (`ubuntu-24.04`, `macos-15`, `windows-2022`) to build all targets and run the loader test on all three operating systems.

## 1.1.0

- Capture decoded 3D textures by dimensions and pixel hash. Load matching 2× to 32× PNGs in the software renderer.
- Filter opaque regions while preserving transparent edges. Fall back to the original texture when a file is missing, invalid or over budget.
- Build with the optional Meson flag and run a loader test without a game. See [the guide](TEXTURE_PACKS.md).
- Fix Apple Clang compilation of texture row offsets and honor the OpenAL build option.
- Display the fork version separately from the DeSmuME 0.9.12 core.

This source release builds on [mkdasher’s 1.0.0](https://github.com/mkdasher/desmume-widescreen/tree/1.0.0). It includes no texture pack, custom Lua HUD, game, replay or emulator build.

## 1.0.0

[mkdasher’s original release](https://github.com/mkdasher/desmume-widescreen/tree/b9c7b658eb8429e6dbd087f402e6606a667cffa7) introduced the widescreen and Lua recording changes.

## Tagging future versions

Use annotated Git tags in the form `MAJOR.MINOR.PATCH`, for example `1.1.0`. Use a patch release for fixes, a minor release for compatible features and a major release for breaking changes.

1. Update `WIDESCREEN_VERSION` in `desmume/src/version.cpp`, the README and this changelog. Keep DeSmuME’s own core identifiers in sync with upstream.
2. Build with the option off and on, run the [loader test](TEXTURE_PACKS.md) and check a known replay. Confirm the tested commit and a clean working tree.
3. Create an annotated tag on that commit. Check the tag with `git show --no-patch <version>` before publishing. Push only the intended branch and tag. Do not move an existing release tag.
