## BT3-Recomp for PS5

This experimental native port of *Dragon Ball Z: Budokai Tenkaichi 3* runs directly
from the PS5 Games screen. It supports DualSense, audio, memory card saves and the
opening movie.

**Source code only.** The PS5 executable contains code generated from your disc.
You must build it locally using your own US PS2 ISO (**SLUS-21678**). No `eboot.bin`,
ISO or extracted game files are included.

### What's new in v0.1.1

- If the stereo device fails to open when the game switches from the opening movie
  to music, the runtime now retries without discarding queued audio or counting it as played.
- Sleeping threads now retain a wakeup received while suspended.
- Routine rendering, audio, disc and synchronization diagnostics are off by default
  on PS5. Error reporting remains enabled.

We tested two separate PS5 launches through COM vs COM battles. Both music channels
received audio during the monitored run. Intermittent silence and loading stalls
remain known issues.

### Build and install

The PS5 tools require an **x86-64 Linux environment**. Native Linux was tested.
The following Windows and Mac routes have not been verified on hardware:

- **Windows x64:** [install Ubuntu in WSL 2](https://github.com/lucasliet/BT3-Recomp/blob/main/docs/ps5/README.md#windows).
  Build under your Linux home directory. For `C:\Games\BT3 USA.iso`, use `ISO="/mnt/c/Games/BT3 USA.iso"`.
- **macOS:** [set up an Ubuntu amd64 VM](https://github.com/lucasliet/BT3-Recomp/blob/main/docs/ps5/README.md#macos).
  Virtualize on Intel or emulate x86-64 on Apple silicon. Copy the game ISO into the VM.

1. Install the [build dependencies](https://github.com/lucasliet/BT3-Recomp/blob/main/docs/ps5/README.md#ubuntu-dependencies)
   inside Linux. Start FTP and ShadowMountPlus on your jailbroken PS5.
2. Extract **Source code (tar.gz)** inside Linux. Open a Linux shell in the project root.
3. Replace the example ISO path and PS5 address below. Close the game completely
   before deploying.

```sh
ISO="/path/to/bt3-usa.iso"
PS5="192.168.1.50"
scripts/ps5/build.sh "$ISO" "$PS5"
```

The build script prepares `dist/ps5/PPSA91678/` and deploys it to `/data/homebrew/PPSA91678/`.
Run `scripts/ps5/build.sh --dry-run "$ISO"` to inspect the commands without changing files,
or `--jobs 4` before the ISO to limit parallelism. The ISO goes to `data/game.iso` automatically,
alongside `data/SLUS_216.78` and `data/BIN/DBZP.BIN`. Wait for ShadowMountPlus to rescan, then open **BT3 Recomp**
from Games. Press **Options** for Start and **touchpad + Options** for settings.
No `ps2x_env.txt` is required. On first launch, choose **New Game** and **Yes**
to create a save on memory card slot 1.

### Updates and known issues

Back up `savedata/` before reinstalling. To update only a rebuilt executable, close
the game and run:

```sh
scripts/ps5/deploy.sh --eboot-only "$PS5" dist/ps5/PPSA91678
```

On a clean PS5 install with default settings, we verified the opening movie, save
creation and loading after a restart, the settings overlay and a COM vs COM battle. Earlier tests also covered
1P vs COM. Boot or loading can occasionally stall, and music was missing in one
session. See the [PS5 guide](https://github.com/lucasliet/BT3-Recomp/blob/main/docs/ps5/README.md#tested-configuration)
for the tested audio settings and troubleshooting steps.
