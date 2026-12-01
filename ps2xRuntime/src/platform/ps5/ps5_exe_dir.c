/*
 * The runtime finds its portable files (savedata/, data/, mods/, the settings) next to the
 * executable. On the PS5 /proc/self/exe does not exist and the getcwd wrap answers "/app0", so the
 * desktop fallback (the current folder's parent) would land on "/". The title folder is /app0, so
 * set PS2X_EXEDIR before main runs; every lookup (main.cpp, ps2x_mods.cpp, ps2_runtime.cpp) honors
 * it first. An explicit PS2X_EXEDIR is left alone.
 */
#ifdef __PS5__

#include <stdlib.h>

__attribute__((constructor(102))) static void ps5_exe_dir_constructor(void) {
    setenv("PS2X_EXEDIR", "/app0", 0);
}

#endif
