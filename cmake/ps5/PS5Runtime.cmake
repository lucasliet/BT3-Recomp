# PS5 platform layer for ps2_runtime (CMAKE_SYSTEM_NAME PS5), included from ps2xRuntime/CMakeLists.txt.
# The shims below are compiled in; the --wrap'd libc names take effect when the title is staged by
# scripts/ps5/native-app-stage.sh. ps5_coroutine_x86_64.S backs ps2_fiber.cpp's asm fiber backend.
set(PS2X_PS5_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/ps5")

target_sources(ps2_runtime PRIVATE
    "${PS2X_PS5_DIR}/ps5_boot_trace.c"
    "${PS2X_PS5_DIR}/ps5_coroutine_x86_64.S"
    "${PS2X_PS5_DIR}/ps5_dir_list.cpp"
    "${PS2X_PS5_DIR}/ps5_exe_dir.c"
    "${PS2X_PS5_DIR}/ps5_heap_size.c"
    "${PS2X_PS5_DIR}/ps5_libc_shims.c"
    "${PS2X_PS5_DIR}/ps5_path_shims.c"
    "${PS2X_PS5_DIR}/ps5_thread_stack.c")
target_include_directories(ps2_runtime PRIVATE "${PS2X_PS5_DIR}")

# Link-time wraps implemented in src/platform/ps5 (passed to native-app-stage.sh as PS5_EXTRA_WRAPS).
set(PS2X_PS5_EXTRA_WRAPS "pthread_create lstat getcwd realpath" CACHE INTERNAL "PS5 --wrap symbols")

# Placeholder: pick a title ID no other installed homebrew uses before the first package.
set(PS2X_PS5_TITLE_ID "PPSA99265" CACHE STRING "PS5 title ID for the BT3 title")
