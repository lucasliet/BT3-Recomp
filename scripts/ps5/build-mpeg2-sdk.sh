#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TOOLCHAIN="$ROOT/.toolchain/ps5"
PREFIX="$TOOLCHAIN/ffmpeg-mpeg2-sdk"
ARCHIVE="$TOOLCHAIN/pkgs/ffmpeg-7.1.5.tar.xz"
SHA256="de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f"

if [[ -f "$PREFIX/lib/libavcodec.a" && -f "$PREFIX/lib/libswscale.a" &&
      -f "$PREFIX/lib/libavutil.a" && -f "$PREFIX/include/libavcodec/avcodec.h" ]]; then
    echo "==> MPEG-2 SDK ready: $PREFIX"
    exit 0
fi

if [[ ! -x "$ROOT/scripts/ps5/ps5-clang" || ! -d "$TOOLCHAIN/sdk" ]]; then
    echo "PS5 toolchain missing; run scripts/ps5/setup-toolchain.sh first" >&2
    exit 1
fi

mkdir -p "$TOOLCHAIN/pkgs" "$TOOLCHAIN/build"
if [[ ! -f "$ARCHIVE" ]]; then
    curl -fL --retry 3 -o "$ARCHIVE.part" https://ffmpeg.org/releases/ffmpeg-7.1.5.tar.xz
    mv "$ARCHIVE.part" "$ARCHIVE"
fi
echo "$SHA256  $ARCHIVE" | sha256sum --check --quiet --strict

BUILD="$(mktemp -d "$TOOLCHAIN/build/ffmpeg-7.1.5.XXXXXXXX")"
tar -xJf "$ARCHIVE" -C "$BUILD"
export PATH="$TOOLCHAIN/sdk/bin:$PATH"

(
    cd "$BUILD/ffmpeg-7.1.5"
    ./configure \
        --prefix="$PREFIX" \
        --cc="$ROOT/scripts/ps5/ps5-clang" \
        --enable-cross-compile --target-os=freebsd --arch=x86_64 \
        --extra-ldflags="-B$TOOLCHAIN/sdk/bin -L$TOOLCHAIN/sdk/target/lib" \
        --extra-libs=-lSceLibcInternal \
        --disable-programs --disable-doc --disable-autodetect --disable-network \
        --disable-avdevice --disable-avfilter --disable-everything \
        --enable-decoder=mpeg2video --enable-parser=mpegvideo \
        --enable-demuxer=mpegps --enable-protocol=file \
        --disable-x86asm --disable-pthreads
    make -j "${PS2X_BUILD_JOBS:-$(nproc)}"
    make install
)

echo "==> MPEG-2 SDK ready: $PREFIX"
