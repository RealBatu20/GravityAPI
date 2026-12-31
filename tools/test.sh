#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# All tests that need no phone. With PRELOADER_SDK also the menu; with GAME=/path/libminecraftpe.so and ANDROID_NDK also
# the real game's own functions, run by qemu-aarch64-static.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/host build/emulator
I="-Isdk/include -Icore/include -Iengine/include -Iruntime/src -Itests/support -Ithird_party"
F="-std=c++20 -O1 -g -Wall -Wextra $I -pthread"
A="-fsanitize=address,undefined -fno-sanitize-recover=undefined"
R="core/src/*.cpp engine/src/*.cpp runtime/src/Api.cpp runtime/src/Client.cpp runtime/src/Server.cpp"
export ASAN_OPTIONS=detect_leaks=0
gcc -std=c99 -Wall -Wextra -Wpedantic -Werror -Isdk/include -c tests/host/header.c -o build/host/header.o
g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -Isdk/include tests/host/header.cpp -ldl -o build/host/header && build/host/header
for t in test_motion test_core; do g++ $F $A core/src/*.cpp tests/host/$t.cpp -o build/host/$t; build/host/$t; done
for t in test_runtime test_api; do g++ $F $A $R tests/host/$t.cpp -rdynamic -ldl -o build/host/$t; build/host/$t; done
g++ $F -fsanitize=thread $R tests/host/test_api.cpp -rdynamic -ldl -o build/host/test_api_threads && build/host/test_api_threads | tail -1
if [ -n "${PRELOADER_SDK:-}" ]; then g++ $F $A -isystem "$PRELOADER_SDK/include" $R runtime/src/Menu.cpp tests/host/test_menu.cpp -ldl -o build/host/test_menu; build/host/test_menu; fi
if [ -n "${GAME:-}" ] && [ -n "${ANDROID_NDK:-}" ]; then
  CXX="$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android28-clang++"
  "$CXX" -std=c++20 -O1 -g -static -Wall -Wextra $I tests/emulator/test_engine.cpp core/src/*.cpp engine/src/Engine.cpp -o build/emulator/test_engine
  qemu-aarch64-static build/emulator/test_engine "$GAME" | tail -1
  "$CXX" -std=c++20 -O2 -static -Wall -Wextra $I $R tests/host/test_runtime.cpp -o build/emulator/test_runtime
  TMPDIR=/tmp qemu-aarch64-static build/emulator/test_runtime | tail -1
fi
python3 -I tools/check_docs.py
echo "all tests passed"
