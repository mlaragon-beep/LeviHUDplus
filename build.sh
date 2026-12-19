#!/usr/bin/env bash
# Usage: ANDROID_NDK=/path/to/ndk ./build.sh /path/to/preloader-android-0.2.3
set -euo pipefail
: "${ANDROID_NDK:?set ANDROID_NDK to your NDK path (r26+ recommended)}"
PRELOADER_DIR="${1:?pass the path to preloader-android-0.2.3}"
OUT=dist/HudPlus
rm -rf build "$OUT"; mkdir -p "$OUT"
cmake -S . -B build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26 -DANDROID_STL=c++_shared \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS="-include cstdlib" -DPRELOADER_DIR="$PRELOADER_DIR"
cmake --build build --target hudplus
cp build/libhudplus.so manifest.json "$OUT"/
echo "Done -> $OUT  (copy this folder into your launcher's mods folder)"
