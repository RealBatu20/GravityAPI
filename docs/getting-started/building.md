# Building

On Linux (also WSL or a cloud machine), with CMake 3.22, Ninja and Python 3.9.

| Variable | What | Where from |
|---|---|---|
| `ANDROID_NDK` | Android NDK **r28c** | developer.android.com/ndk |
| `PRELOADER_LIB` | `libpreloader.so`, arm64-v8a | inside the LeviLauncher 1.7.8 APK, `lib/arm64-v8a/`. Only linked against, not packed |
| `PRELOADER_SDK` | folder with `include/pl` | github.com/LiteLDev/preloader-android, commit `cc08b40a31471d3e2dedb267f5f17b28da2b0604` |
| `FMT_DIR` | fmt **11.2.0** | github.com/fmtlib/fmt |

```sh
export ANDROID_NDK=... PRELOADER_LIB=... PRELOADER_SDK=... FMT_DIR=...
tools/build.sh                # GravityAPI and all examples, into dist/
tools/build.sh ../RocketBoots # a mod of yours, into its own dist/
```

The script checks each library: arm64, 16 KiB pages, one `PLGetModRegistration`, no foreign libraries, every `pl::` function known to the launcher.

## In your own CMake project

```cmake
include(<SDK>/sdk/cmake/GravityAPI.cmake)
gravityapi_add_mod(MyMod SOURCES Mod.cpp)
```

You only want the headers? `sdk/include` is enough: nothing of GravityAPI is linked, it is found while the game runs.

## Tests

```sh
tools/test.sh                                          # no phone, no game needed
GAME=/path/libminecraftpe.so tools/test.sh             # also the game's own functions, in qemu-aarch64-static
```

## An NDK that lost its links

Some zip programs turn the NDK's links into small text files (`clang++` contains the word `clang`). Then the compiler "is not executable". Unpack it with `unzip` on Linux, or replace those files by links and `chmod +x` the `bin` folder.
