# BT3-Recomp: PS5 installation guide

## Requirements

- A jailbroken PS5 with FTP (default port `2121`) and ShadowMountPlus (API port `10101`)
  reachable from the build PC. Allow space for the game data (about 2.9 GB), executable and saves.
- Your own US PS2 ISO, **SLUS-21678**. Other regional executables do not match the function map.
- Linux x86-64 with SSE4.1, a C++20 compiler, CMake 3.21 or newer, Ninja, Make, Git,
  `curl`, `unzip`, `xz`, `bsdtar` and [uv](https://docs.astral.sh/uv/).
  The host build also needs the [PC build dependencies](../../games/bt3/README.md#requirements).
  Install `bsdtar` even if you already have 7-Zip: the staging script uses it directly.

## Choose a build environment

The PS5 toolchain downloads Linux x86-64 executables. The Windows and macOS CI
jobs build desktop targets, not `eboot.bin`. Native Linux x86-64 is the tested
route. The WSL 2 and virtual machine instructions below are unverified alternatives.

### Windows

On an x64 Windows 11 or recent Windows 10 system, open **PowerShell as Administrator**:

```powershell
wsl --list --online
wsl --install -d Ubuntu-24.04
```

If you already have Ubuntu installed, skip installation. Restart Windows if prompted,
open Ubuntu and create your Linux user. In PowerShell, run `wsl --list --verbose`
and check that Ubuntu shows version `2`. For a version `1` installation, run
`wsl --set-version Ubuntu-24.04 2`, substituting the exact distribution name shown.
See [Microsoft's WSL installation guide](https://learn.microsoft.com/windows/wsl/install).

Run all remaining commands **in Ubuntu**, not PowerShell. Extract the source or clone
the repository under your Linux home directory, not `/mnt/c`. You can leave the ISO
on Windows: `C:\Games\BT3 USA.iso` becomes `ISO="/mnt/c/Games/BT3 USA.iso"` in Bash.
Use that value instead of the example `ISO` line below.
On Windows on Arm, use an x86-64 Linux machine rather than an ARM64 WSL distribution.

### macOS

Use a Linux VM such as [UTM](https://mac.getutm.app/) with an **Ubuntu 24.04 amd64**
installer. The Ubuntu installer image and your PS2 game ISO are separate files.

- **Intel Mac:** choose **Virtualize** and install x86-64 Ubuntu.
- **Apple silicon:** choose **Emulate** and select **x86_64**. An ARM64 Ubuntu VM
  does not run this toolchain natively. Emulating a full build can be slow; a remote
  x86-64 Linux host is another option.

Give the guest enough disk space for the source, SDKs, build output and game image.
Enable networking so the guest can reach the PS5. Copy the game ISO into the guest
and extract the source there. For example, use `ISO="$HOME/Games/BT3 USA.iso"`
if that is where you copied it. Run the commands below in Ubuntu, not macOS Terminal.

### Ubuntu dependencies

In the Linux shell, run `uname -m`. It must print `x86_64`. Check for SSE4.1 with
`grep -m1 -o 'sse4_1' /proc/cpuinfo` before building. If there is no match, use a
guest CPU with SSE4.1 support or switch to a compatible host.

On Ubuntu 24.04, install the host tools and libraries:

```sh
sudo apt update
sudo apt install build-essential clang cmake ninja-build pkg-config git curl unzip \
  xz-utils python3 rsync libarchive-tools libarchive-dev p7zip-full xorg-dev \
  libgl1-mesa-dev libglu1-mesa-dev libavcodec-dev libavformat-dev libavutil-dev \
  libswresample-dev libswscale-dev
```

Install [uv for Linux](https://docs.astral.sh/uv/getting-started/installation/)
in that same environment and verify it with `uv --version`. For a release build,
extract the **Source code (tar.gz)** archive inside Linux to preserve script permissions.

## Build on Linux

Run these commands from the project root in one Linux shell. Replace the example
path and address. Keep the original ISO outside
the build output directory.

```sh
ISO="/path/to/bt3-usa.iso"
PS5="192.168.1.50"
test -r "$ISO" && echo "ISO is readable"
curl --connect-timeout 5 --max-time 15 -fsS "ftp://$PS5:2121/" > /dev/null
```

If you do not see `ISO is readable` or the FTP check fails, correct the path or
network settings before continuing. Use the PS5's LAN address, not `localhost`.
If FTP uses a custom port, replace `2121` in the check and pass the port to the
deploy script.

```sh
scripts/ps5/build.sh "$ISO"
```

This single command checks dependencies, generates game code, prepares the toolchain,
graphics libraries and MPEG-2 decoder, compiles the title, checks the US executable and
assembles `dist/ps5/PPSA91678/`. Keep this directory private: it contains your game.

Useful options:

- `scripts/ps5/build.sh --dry-run "$ISO"` prints every command without changing files
  or uploading anything.
- `scripts/ps5/build.sh --install-deps "$ISO"` asks the existing setup tool to install
  missing Linux dependencies. The package manager may request your password. Install
  `uv` first and use the Ubuntu package list above if automatic installation is unavailable.
- `scripts/ps5/build.sh --jobs 4 "$ISO"` limits parallelism when memory is limited.
  `PS2X_BUILD_JOBS=4` is also supported.
- `scripts/ps5/build.sh "$ISO" "$PS5"` builds and then deploys. **Close the game first.**
  The default without a PS5 address only prepares the files.

Repeat the same command after source changes. Existing toolchains and SDKs are reused;
rerun after updating the pinned dependencies in `scripts/ps5/packages.lock`.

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
