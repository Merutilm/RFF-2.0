#!/bin/bash

set -euo pipefail
cd "$(dirname "$0")" || exit 1

ROOT_DIR="$PWD"
EXPORT_DIR="$ROOT_DIR/export"

# FFmpeg for Windows (shared build), which contains bin, include and lib. NVENC is disabled if it does not exist.
FFMPEG_ROOT="${FFMPEG_ROOT:-/opt/mingw/ffmpeg}"

mkdir -p "$EXPORT_DIR"

# Linux x86-64
cmake -S "$ROOT_DIR" \
        -B "$EXPORT_DIR/build-linux" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="cmake/linux-x86_64.cmake" \
        -DRFF_BUILD_PROFILE=Release \
        -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$ROOT_DIR/bin" \
        -DGMP_STATIC="/usr/local/lib/gmp-general/libgmp.a"
cmake --build "$EXPORT_DIR/build-linux"


## Windows x86-64
cmake -S "$ROOT_DIR" \
      -B "$EXPORT_DIR/build-windows" -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="cmake/windows-x86_64-cross.cmake" \
      -DMSYS2_CLANG="/opt/mingw" \
      -DRFF_BUILD_PROFILE=Release \
      -DVulkan_INCLUDE_DIR=/opt/mingw/include \
      -Dglfw3_DIR=/opt/mingw/lib/cmake/glfw3 \
      -DVulkan_LIBRARY=/opt/mingw/lib/libvulkan-1.dll.a \
      -DFFMPEG_ROOT="$FFMPEG_ROOT" \
      -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$ROOT_DIR/bin"

cmake --build "$EXPORT_DIR/build-windows"

# ZIP packages


cp windows_dependency/* bin
if [ -f "$FFMPEG_ROOT/lib/libavcodec.dll.a" ]; then
    # swresample is required by avcodec
    for LIB in avcodec avformat avutil swresample; do
        cp "$FFMPEG_ROOT/bin/$LIB"-*.dll bin
    done
fi
zip -r -FS RFF-windows.zip bin/RFF.exe bin/*.dll res shaders/out
zip -r -FS RFF-linux.zip bin/RFF res shaders/out
rm bin/*.dll

echo "Build and packaging completed."