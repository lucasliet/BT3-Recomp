# Build switches for CMAKE_SYSTEM_NAME PS5 (cmake/toolchains/PS5.cmake). Included from the top-level
# CMakeLists.txt before the subprojects declare their option()s, so these cached values win.
#
# Only the runtime is cross-compiled: the recompiler and the analyzer are host tools. Generate the
# game code on the PC first (games/bt3/setup.py, phase 0), then configure this tree for the PS5.
enable_language(ASM)

set(PS2X_BUILD_RECOMP OFF CACHE BOOL "Host tool, not built for the PS5" FORCE)
set(PS2X_BUILD_ANALYZER OFF CACHE BOOL "Host tool, not built for the PS5" FORCE)
set(PS2X_BUILD_PROBES OFF CACHE BOOL "Desktop dev probes, not built for the PS5" FORCE)

# The toolchain passes the SDK paths through CMAKE_<LANG>_COMPILER_LAUNCHER; sccache would replace it.
set(PS2X_ENABLE_SCCACHE OFF CACHE BOOL "The PS5 toolchain owns the compiler launcher" FORCE)

# Vulkan renderers: paraLLEl-GS and the engine seam (seamvk). The PS5 title renders through
# ps5-opengl (GL 3.3/4.6 over EGL); a Vulkan path is a later, optional step.
set(PS2X_DISABLE_PGS ON CACHE BOOL "No Vulkan GS backend on the PS5" FORCE)
set(PS2X_DISABLE_SEAMVK ON CACHE BOOL "No native Vulkan renderer on the PS5" FORCE)

# The external video override uses the desktop FFmpeg stack. The native MPEG stub can use a smaller SDK.
set(PS2X_ENABLE_FFMPEG OFF CACHE BOOL "No desktop FFmpeg on the PS5" FORCE)
set(PS2X_PS5_MPEG2_PREFIX "" CACHE PATH "PS5 static FFmpeg SDK for the native MPEG-2 opening")

# Installation option A: data/ is extracted on the PC and copied over FTP, so the front-end's
# libarchive installer stays out for now (option B, on the console, comes later).
set(PS2X_ENABLE_FRONTEND_ARCHIVE OFF CACHE BOOL "Installer runs on the PC for the PS5 (option A)" FORCE)

# D3D11 is gated on WIN32 and the evdev pad reader on UNIX AND NOT APPLE; the PS5 platform module
# (cmake/platforms/Platform/PS5.cmake) sets neither, so both stay out without a switch here.

set(PS2X_IS_PS5 ON)

# ps5-opengl: GL/EGL headers for bt3gl (raylib) and the ImGui GL3 backend. The static GL libraries
# (libPS5OpenGLCore33.a) are linked by scripts/ps5/native-app-stage.sh, not here.
add_library(ps2x_ps5_gl INTERFACE)
target_include_directories(ps2x_ps5_gl INTERFACE "${PS5_OPENGL_PREFIX}/include")
