# BT3-Recomp: PS5 installation guide

## Requirements

- A jailbroken PS5 with FTP (default port `2121`) and ShadowMountPlus (API port `10101`)
  reachable from the build PC. Allow space for the game data (about 2.9 GB), executable and saves.
- Your own US PS2 ISO, **SLUS-21678**. Other regional executables do not match the function map.
- Linux x86-64 with SSE4.1, a C++20 compiler, CMake 3.21 or newer, Ninja, Make, Git,
  `curl`, `unzip`, `xz`, `bsdtar` and [uv](https://docs.astral.sh/uv/).
  The host build also needs the [PC build dependencies](../../games/bt3/README.md#requirements).
  Install `bsdtar` even if you already have 7-Zip: the staging script uses it directly.

## Build on Linux

Extract the source archive or clone the repository. Run these commands from the project
root in one shell. Replace the example paths and address. Keep the original ISO outside
the build output directory.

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
```

The first step generates game code from your disc. The next three prepare the PS5
toolchain, graphics libraries and opening movie decoder under `.toolchain/ps5/`.
If the compiler runs out of memory, replace `-j "$(nproc)"` with `-j 4`.
The last step checks the US executable and assembles `dist/ps5/PPSA91678/`.
This directory contains your game and must not be redistributed.

## Install on the console

Close BT3 completely. Returning to the home screen can leave it suspended.
Start FTP and ShadowMountPlus, then run:

```sh
scripts/ps5/deploy.sh "$PS5" dist/ps5/PPSA91678
```

If you use different ports, append the FTP port followed by the ShadowMountPlus API
port. The script uploads the executable last and requests a rescan. Wait for the scan
to finish, then select **BT3 Recomp** from Games.
If the first launch fails with `0x80940033`, request another scan and wait for it
to finish before trying again. This resolved the error during a clean install.

```sh
curl -fsS -X POST "http://$PS5:10101/api/v1/scan" -H 'Content-Type: application/json' -d '{}'
```

### File locations

All paths below are relative to `/data/homebrew/PPSA91678/` on the console.

| Path | Purpose |
| --- | --- |
| `eboot.bin` | Native PS5 executable built from your disc |
| `sce_sys/` | Title metadata and icon |
| `data/game.iso` | Your disc image, placed automatically |
| `data/SLUS_216.78` | Boot executable extracted from the ISO |
| `data/BIN/DBZP.BIN` | Game overlay extracted from the ISO |
| `savedata/` | Memory card and settings. Back up before reinstalling. |
| `ps2x_env.txt` | Optional startup settings |
| `boot.txt`, `logs/bt3.log` | Startup and runtime logs |

### Tested configuration

**Start with the defaults.** A clean install reached the opening movie, created a save
and ran a COM vs COM battle without `ps2x_env.txt`. No settings file is required.

An earlier test used the optional overrides below. To reproduce that test, use FTP
to edit `/data/homebrew/PPSA91678/ps2x_env.txt`, then restart the game. The first line changes
sound synchronization. The others disable optional diagnostics. Leave `PS2X_MCLOG`
empty: even `0` enables memory card logging.

```text
PS2X_BT3_SNDACK=0
PS2X_PROFILE=0
PS2X_MCLOG=
PS2X_SCHED_DEBUG=0
PS2X_FRAMEPROF=0
PS2X_GIFLOCKSTAT=0
```

## Controls and saves

| DualSense input | Action |
| --- | --- |
| Options | Start / pause |
| Touchpad click | Select |
| Touchpad click + Options | Open or close settings |
| D-pad / X / Circle | Navigate / select / leave an adjustment |

If the game pauses when you close settings, choose **Continue Battle**.
On first launch, choose **New Game**, then **Yes** to create a save on memory card slot 1.
Wait for **Save successful**. On the next launch, wait for **Load successful**
and choose **Continue**.

## Update an existing installation

If only the executable changed, rebuild it, close the game and run the following
with `PS5` set to your console's address. This skips the ISO and saves.

```sh
scripts/ps5/deploy.sh --eboot-only "$PS5" dist/ps5/PPSA91678
```

## Troubleshooting

- **Title missing or update not visible:** check the ShadowMountPlus API and rescan.
  An uploaded `eboot.bin` alone does not confirm that the launcher refreshed the title.
- **Opening movie missing:** build the MPEG-2 SDK before configuring, then rebuild and
  deploy the executable.
- **Boot or loading stalls, or music is missing:** these are known intermittent issues.
  Save the log before relaunching:

  ```sh
  scripts/ps5/fetch-log.sh "$PS5" /data/homebrew/PPSA91678/logs/bt3.log > bt3.log
  ```

See [development notes](development.md) for the build layout, tests and project history.
