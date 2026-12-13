<div align="center">
  <img src="ps2xRuntime/assets/background.png" alt="BT3-Recomp" width="100%">
</div>

# BT3-Recomp for PS5

An experimental native PS5 port of *Dragon Ball Z: Budokai Tenkaichi 3*. The game boots
directly from the PS5 Games screen and supports DualSense, audio, the opening movie and
memory card saves.

**This is a source-only release.** You need your own US PS2 disc image (**SLUS-21678**).
The build translates code from your disc into a native `eboot.bin`. Neither the executable
nor the game data is included.

## Build and play

You need a jailbroken PS5 running FTP and ShadowMountPlus. The PS5 build tools run
inside **x86-64 Linux**. Native Linux was tested. For other hosts, see
[Windows with WSL 2](docs/ps5/README.md#windows) or [macOS with a Linux VM](docs/ps5/README.md#macos).
Install the [build dependencies](docs/ps5/README.md#ubuntu-dependencies) inside Linux. Download and
extract the [source code](https://github.com/lucasliet/BT3-Recomp/releases) or clone this
repository. Open a terminal in the project root.

1. Set `ISO` to your disc image and `PS5` to your console's IP address.
2. Run the commands below in order. **Close the game completely before deploying.**
3. Wait for ShadowMountPlus to rescan, then open **BT3 Recomp** from Games.

```sh
ISO="/path/to/bt3-usa.iso"
PS5="192.168.1.50"

uv run --no-project python games/bt3/setup.py "$ISO" --gen-only
scripts/ps5/setup-toolchain.sh
scripts/ps5/build-gl-sdk.sh
bash scripts/ps5/build-mpeg2-sdk.sh
scripts/ps5/configure.sh
cmake --build build-ps5 --target ps2x_ps5_title -j "$(nproc)"
scripts/ps5/stage-game-data.sh "$ISO"
scripts/ps5/deploy.sh "$PS5" dist/ps5/PPSA91678
```

The scripts prepare the disc files and install the game in `/data/homebrew/PPSA91678/`.
You do not need to upload the ISO separately. **Back up `savedata/` before reinstalling.**

## Playing on PS5

Press **Options** for Start or click the **touchpad** for Select. Press **touchpad + Options**
to open or close settings. Use the D-pad to navigate, **X** to select and **Circle** to
leave an adjustment.

Console tests covered save loading, the opening movie, menus, 1P vs COM and COM vs COM.
Fights have run at roughly 46–54 fps. Boot or loading can occasionally stall, and music
was missing in one session. See the [PS5 guide](docs/ps5/README.md) for the tested
configuration, file locations, updates and troubleshooting.

## Project and license

This fork builds on [BT3-Recomp](https://github.com/z3xox/BT3-Recomp),
[PS2Recomp](https://github.com/ran-j/PS2Recomp) and the PS5 platform work from
[BattleShip-Remix](https://github.com/lucasliet/BattleShip-remix).

[PS5 development notes](docs/ps5/development.md) · [Original PC documentation](README-PC.md) ·
[Contributors](docs/CONTRIBUTORS.md) · [GPL-3.0](LICENSE) · [Third-party notices](THIRD-PARTY-NOTICES.md)
