/*
 * Environment the PS5 title boots with, set before main runs. A title has no command line and no
 * shell, so everything the desktop build takes from argv or from exported variables is decided here.
 * Every value is a default: a variable that is already set is left alone.
 *
 * - PS2X_EXEDIR: the runtime finds its portable files (savedata/, data/, assets/, the settings) next
 *   to the executable. /proc/self/exe does not exist and the getcwd wrap answers "/app0", so the
 *   desktop fallback (the current folder's parent) would land on "/".
 * - PS2X_NOFRONTEND: the ImGui front-end (install wizard, file picker) is desktop UI; the title
 *   boots the game directly.
 * - PS2X_WINDOW_MODE / PS2X_WINDOW_W / PS2X_WINDOW_H: ps5-opengl's SDL2 video driver accepts exactly
 *   one fixed 1920x1080 OpenGL window that is not resizable (integration/SDL2/SDL_ps5g19.c), while
 *   the runtime's default is a resizable 1280x720 one. Borderless mode (1) is the non-resizable
 *   path. These three are forced: no settings.toml value can produce a window the driver refuses.
 * - PS2X_DEFAULT_BOOT_ELF: the guest ELF, from whichever layout was copied to the console.
 * - PS2X_CD_IMAGE: the disc image, when the data was copied as the ISO itself.
 */
#ifdef __PS5__

#include <stdlib.h>
#include <sys/stat.h>

void ps5_boot_trace(const char *step);

#define PS5_TITLE_DIR "/app0"

/* Folder layout written by the desktop front-end's install wizard (data/ extracted from the disc). */
static const char *const kInstalledBootElf = PS5_TITLE_DIR "/data/Modules/BOOT";
/* Disc-image layout staged by scripts/ps5/stage-game-data.sh: the boot ELF beside the ISO, plus
 * data/BIN/DBZP.BIN, which the guest opens as a host file. */
static const char *const kDiscBootElf = PS5_TITLE_DIR "/data/SLUS_216.78";
static const char *const kDiscImage = PS5_TITLE_DIR "/data/game.iso";

/**
 * Tells whether a regular file exists at path.
 * @param path absolute path in the title folder
 * @returns 1 when it is a regular file, 0 otherwise
 */
static int ps5_file_exists(const char *path) {
    struct stat info;
    return stat(path, &info) == 0 && S_ISREG(info.st_mode);
}

__attribute__((constructor(102))) static void ps5_boot_env_constructor(void) {
    setenv("PS2X_EXEDIR", PS5_TITLE_DIR, 0);
    setenv("PS2X_NOFRONTEND", "1", 0);
    setenv("PS2X_WINDOW_MODE", "1", 1);
    setenv("PS2X_WINDOW_W", "1920", 1);
    setenv("PS2X_WINDOW_H", "1080", 1);
    if (ps5_file_exists(kInstalledBootElf)) {
        setenv("PS2X_DEFAULT_BOOT_ELF", kInstalledBootElf, 0);
        ps5_boot_trace("boot data: installed folder layout (data/Modules/BOOT)");
        return;
    }
    setenv("PS2X_DEFAULT_BOOT_ELF", kDiscBootElf, 0);
    if (!ps5_file_exists(kDiscBootElf)) {
        ps5_boot_trace("boot data: MISSING, expected data/Modules/BOOT or data/SLUS_216.78 in the title folder");
        return;
    }
    if (ps5_file_exists(kDiscImage)) {
        setenv("PS2X_CD_IMAGE", kDiscImage, 0);
        ps5_boot_trace("boot data: disc image layout (data/SLUS_216.78 + data/game.iso)");
        return;
    }
    ps5_boot_trace("boot data: data/SLUS_216.78 without data/game.iso, reading loose files from data/");
}

#endif
