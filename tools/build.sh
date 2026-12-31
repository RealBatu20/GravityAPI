#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# tools/build.sh [folder of your own mod]   without a folder: the runtime and all examples of this SDK, packed into dist/
# Needs ANDROID_NDK (r28c), PRELOADER_LIB, PRELOADER_SDK, FMT_DIR: docs/getting-started/building.md
set -euo pipefail
sdk="$(cd "$(dirname "$0")/.." && pwd)"
: "${ANDROID_NDK:?path of the Android NDK r28c}" "${PRELOADER_LIB:?path of libpreloader.so}" "${PRELOADER_SDK:?folder with include/pl}" "${FMT_DIR:?folder of fmt 11.2.0}"
src="$(cd "${1:-$sdk}" && pwd)"
cmake -S "$src" -B "$src/build/android" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release -DPRELOADER_LIB="$PRELOADER_LIB" -DPRELOADER_SDK="$PRELOADER_SDK" -DFMT_DIR="$FMT_DIR" -DGRAVITYAPI_SDK="$sdk" >/dev/null
cmake --build "$src/build/android"
python3 -I "$sdk/tools/package.py" "$src" "$ANDROID_NDK" "$PRELOADER_LIB"
