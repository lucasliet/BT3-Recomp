# PS5 platform layer for ps2_runtime (CMAKE_SYSTEM_NAME PS5), included from ps2xRuntime/CMakeLists.txt.
# The shims below are compiled in; the --wrap'd libc names take effect when the title is staged by
# scripts/ps5/native-app-stage.sh. ps5_coroutine_x86_64.S backs ps2_fiber.cpp's asm fiber backend.
set(PS2X_PS5_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/ps5")

# Sources the runtime library itself calls: an archive member is only pulled in when referenced.
target_sources(ps2_runtime PRIVATE
    "${PS2X_PS5_DIR}/ps5_coroutine_x86_64.S"
    "${PS2X_PS5_DIR}/ps5_dir_list.cpp"
    "${PS2X_PS5_DIR}/ps5_libc_shims.c")
# Constructors, --wrap targets and data symbols nothing references by name until the title is
# staged: compiled straight into the runner object, or the relocatable link would drop them.
set(PS2X_PS5_RUNNER_SOURCES
    "${PS2X_PS5_DIR}/ps5_boot_env.c"
    "${PS2X_PS5_DIR}/ps5_boot_trace.c"
    "${PS2X_PS5_DIR}/ps5_heap_size.c"
    "${PS2X_PS5_DIR}/ps5_clock_probe.c"
    "${PS2X_PS5_DIR}/ps5_alloc_probe.c"
    "${PS2X_PS5_DIR}/ps5_fast_clock.c"
    "${PS2X_PS5_DIR}/ps5_gpu_stat.c"
    "${PS2X_PS5_DIR}/ps5_small_alloc.c"
    "${PS2X_PS5_DIR}/ps5_log.c"
    "${PS2X_PS5_DIR}/ps5_path_shims.c"
    "${PS2X_PS5_DIR}/ps5_thread_exit.c"
    "${PS2X_PS5_DIR}/ps5_thread_stack.c")
target_sources(ps2EntryRunner PRIVATE ${PS2X_PS5_RUNNER_SOURCES})
set_source_files_properties(${PS2X_PS5_RUNNER_SOURCES} PROPERTIES
    SKIP_UNITY_BUILD_INCLUSION ON
    SKIP_PRECOMPILE_HEADERS ON)
target_include_directories(ps2_runtime PRIVATE "${PS2X_PS5_DIR}")

# Link-time wraps implemented in src/platform/ps5 (passed to native-app-stage.sh as PS5_EXTRA_WRAPS).
set(PS2X_PS5_EXTRA_WRAPS "pthread_create lstat readlink getcwd realpath __cxa_thread_atexit_impl clock_gettime sceAgcDriverSubmitDcb sceAgcSuspendPoint sceKernelUsleep usleep" CACHE INTERNAL "PS5 --wrap symbols")

# PPSA plus five digits. 91678 (from SLUS-21678) stays out of the sequential 99xxx homebrew IDs, where
# another project on the same console already took the previous one by accident.
set(PS2X_PS5_TITLE_ID "PPSA91678" CACHE STRING "PS5 title ID for the BT3 title")

# The title folder (eboot.bin, sce_sys, sce_module) from the relocatable runner object, staged by
# scripts/ps5/native-app-stage.sh into dist/ps5/PS2X_PS5_TITLE_ID. The game data (data/) is not part
# of the package: it is extracted on the PC and copied over FTP (installation option A).
set(PS2X_PS5_TITLE_DIR "${CMAKE_SOURCE_DIR}/scripts/ps5/title")
set(PS2X_PS5_ICON "${CMAKE_BINARY_DIR}/ps5-icon0.png")
set(PS2X_PS5_HOST_PYTHON "${PS5_TOOLCHAIN_ROOT}/venv/bin/python")
add_custom_command(OUTPUT "${PS2X_PS5_ICON}"
    COMMAND "${PS2X_PS5_HOST_PYTHON}" -I "${PS2X_PS5_TITLE_DIR}/make_icon.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.png" "${PS2X_PS5_ICON}"
    DEPENDS "${PS2X_PS5_TITLE_DIR}/make_icon.py" "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.png"
    COMMENT "Writing the PS5 title icon"
    VERBATIM)
add_custom_target(ps2x_ps5_title
    COMMAND "${CMAKE_COMMAND}" -E env
        "PS5_EXTRA_SDK_LIBS=libScePad.so libSceUserService.so libSceSystemService.so libSceAudioOut.so libSceVideoOut.so"
        "PS5_EXTRA_WRAPS=${PS2X_PS5_EXTRA_WRAPS}"
        "PS5_HEAP_FRONT_END=1"
        "PS5_APP_ASSETS=${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "PS5_APP_FILES=${CMAKE_SOURCE_DIR}/games/bt3/fps60_sites.txt ${CMAKE_SOURCE_DIR}/LICENSE"
        "PS5_CMAKE=${CMAKE_COMMAND}"
        "PS5_DIST_DIR=${CMAKE_SOURCE_DIR}/dist/ps5"
        "PS5_DIST_ZIP=BT3-Recomp-ps5-${PS2X_PS5_TITLE_ID}.zip"
        bash "${CMAKE_SOURCE_DIR}/scripts/ps5/native-app-stage.sh" "${CMAKE_BINARY_DIR}/ps5-app"
        "${PS2X_PS5_TITLE_ID}" "$<TARGET_FILE:ps2EntryRunner>" "${PS2X_PS5_TITLE_DIR}/param.json" "${PS2X_PS5_ICON}"
    DEPENDS ps2EntryRunner "${PS2X_PS5_ICON}"
    USES_TERMINAL
    VERBATIM
    COMMENT "Staging the PS5 title ${PS2X_PS5_TITLE_ID}")
