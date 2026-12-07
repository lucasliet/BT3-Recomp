#!/usr/bin/env bash
# Runs one Linux fight without a window, for measurement: the game starts by itself, goes through the menus
# and a fight begins 75 to 90 seconds after launch. The video settings are the PS5 defaults (render scale 3,
# 60 fps mode) when the runner has no settings file yet.
#
# usage: linux-fight.sh <runner binary> <workdir> <seconds> [VAR=VALUE ...]
# env:   PS2X_DEFAULT_BOOT_ELF, PS2X_CD_IMAGE   the player's own files (required)
#        PS2X_SAMP_FILE                          with PS2X_SAMP=1: at second 80 the sampler tables are emptied,
#                                                so the dumps hold the fight only; every 15 seconds after that
#                                                the dumps are rewritten
#        PS2X_SHOT_DIR                           when set, a screenshot (shot_NN.png) every 12 seconds
# The game's log is <workdir>/fight.log.
set -u
runner=$1; work=$2; seconds=$3; shift 3
: "${PS2X_DEFAULT_BOOT_ELF:?set PS2X_DEFAULT_BOOT_ELF}" "${PS2X_CD_IMAGE:?set PS2X_CD_IMAGE}"
export PS2X_DEFAULT_BOOT_ELF PS2X_CD_IMAGE
mkdir -p "$work"
settings=$(dirname "$runner")/savedata/settings.toml
if [ ! -f "$settings" ]; then
    mkdir -p "$(dirname "$settings")"
    printf '[video]\nrender_scale = 3\nfps60 = true\n' > "$settings"
fi
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy PS2X_NOFRONTEND=1 PS2X_WINDOW_W=1920 PS2X_WINDOW_H=1080 \
PS2X_AUTOSTART=1 env "$@" timeout "$seconds" "$runner" > "$work/fight.log" 2>&1 &
pid=$!
for ((t = 1; t <= seconds; t++)); do
    kill -0 "$pid" 2>/dev/null || break
    timeout 1 tail -f /dev/null
    if [ -n "${PS2X_SAMP_FILE:-}" ]; then
        if (( t == 80 )); then
            touch "$PS2X_SAMP_FILE.reset"
        elif (( t % 15 == 0 )); then
            touch "$PS2X_SAMP_FILE.dump"
        fi
    fi
    if [ -n "${PS2X_SHOT_DIR:-}" ] && (( t % 12 == 0 )); then
        mkdir -p "$PS2X_SHOT_DIR"
        touch "$PS2X_SHOT_DIR/shot.req"; timeout 2 tail -f /dev/null
        if [ -f "$PS2X_SHOT_DIR/shot.png" ]; then
            mv "$PS2X_SHOT_DIR/shot.png" "$PS2X_SHOT_DIR/shot_$(printf %02d $((t / 12))).png"
        fi
    fi
done
wait "$pid" 2>/dev/null
