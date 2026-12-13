# PS5 development notes

For installation and controls, see the [player guide](README.md).

This fork started from [BT3-Recomp at `e22a34b`](https://github.com/z3xox/BT3-Recomp/commit/e22a34b).
It adapts the PS5 platform layer from [BattleShip-Remix](https://github.com/lucasliet/BattleShip-remix)
and boots the game directly at 1920×1080 without the desktop front-end.

## Build layout

| Path | Responsibility |
| --- | --- |
| `cmake/toolchains/PS5.cmake`, `cmake/platforms/Platform/PS5.cmake` | Cross-compilation and relocatable linking |
| `cmake/ps5/PS5Options.cmake` | Exclude host tools and desktop backends from the PS5 build |
| `cmake/ps5/PS5Runtime.cmake` | Platform sources, linker wrappers and `ps2x_ps5_title` target |
| `scripts/ps5/packages.lock` | SDK and toolchain revisions |
| `scripts/ps5/build-gl-sdk.sh` | PS5 OpenGL and SDL2 |
| `scripts/ps5/build-mpeg2-sdk.sh` | Minimal FFmpeg build for MPEG-2 playback |
| `scripts/ps5/native-app-stage.sh` | Assemble the executable and metadata without replacing `data/` |
| `ps2xRuntime/src/platform/ps5/` | Boot paths, filesystem, memory, fibers and logging |

## Verification

```sh
bash scripts/ps5/test-fiber-asm.sh
bash scripts/ps5/test-diagnostics.sh
bash scripts/ps5/test-thread-state.sh
uv run --no-project python -m unittest discover -s scripts/ps5/tests -p 'test_*.py'
scripts/check-no-game-content.sh
```

For a headless Linux smoke test, configure with `-DPS2X_ENABLE_FFMPEG=OFF`,
`-DPS2X_FIBER_FORCE_ASM=ON`, `-DPS2X_ENABLE_FRONTEND_ARCHIVE=OFF` and
`-DPS2X_DISABLE_SEAMVK=ON`. Run with `SDL_VIDEODRIVER=offscreen`. This does not
test the PS5 movie decoder.

The [release workflow](../../.github/workflows/release.yml) builds the PS5 runtime
without disc data. Building the full title and testing it on hardware require a local
ISO. Keep generated code, extracted files, the ISO and the staged title out of Git.

## Project history

These engineering records are in Portuguese and describe earlier milestones:
[feasibility](plano-viabilidade.md), [initial checklist](CHECKLIST.md),
[first build](fase1-resultado.md) and [console test log](plano-console.md).
