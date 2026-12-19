# WiDeScreen releases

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
