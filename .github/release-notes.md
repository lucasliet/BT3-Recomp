## Highlights

- 

## Install

No game binary and no game data are included, and none ever will be: the game's code is recompiled from
**your own** *Dragon Ball Z: Budokai Tenkaichi 3* USA disc image (SLUS-21678) on your machine, so a prebuilt
game would contain the game itself. Download the source code of this release (below, or
`git clone --branch <tag> https://github.com/lucasliet/BT3-Recomp`) and build it with your ISO.

**Linux:** `./scripts/build-linux.sh --iso /path/to/bt3-usa.iso`. To build a folder that also runs on
Ubuntu 22.04 and 24.04, use `./scripts/build-linux-portable.sh /path/to/bt3-usa.iso` (needs Docker or Podman).

**Windows:** in PowerShell, `.\scripts\install-deps-windows.ps1`, then
`.\scripts\build-windows.ps1 -Iso "C:\path\to\bt3-usa.iso"`.

**macOS (experimental):** `brew install cmake ninja pkg-config ffmpeg`, then
`./scripts/build-macos.sh --iso /path/to/bt3-usa.iso`.

**PlayStation 5 (homebrew):** needs a jailbroken PS5 and a Linux x86-64 PC to build. Generate the game code
with `python3 games/bt3/setup.py /path/to/bt3-usa.iso --gen-only`, then prepare the toolchain with
`scripts/ps5/setup-toolchain.sh` and `scripts/ps5/build-gl-sdk.sh`, build with `scripts/ps5/configure.sh` and
`cmake --build build-ps5 --target ps2x_ps5_title`, add the game data with
`scripts/ps5/stage-game-data.sh /path/to/bt3-usa.iso`, and copy `dist/ps5/PPSA91678/` to `/data/homebrew/`.
See [docs/ps5/README.md](https://github.com/lucasliet/BT3-Recomp/blob/main/docs/ps5/README.md).

The README has the requirements and every build option.

## What this release checks

Before the draft is created, the recompiler, the analyzer and the runtime are compiled for Linux, Windows,
macOS and PS5, and the tagged tree is checked for game content. The game itself is only ever compiled on the
player's machine.
