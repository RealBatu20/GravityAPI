# For AI agents working with this SDK

You are in the GravityAPI SDK by TheRealBatu: C++20 for native mods of Minecraft Bedrock 1.26.71.1 (arm64) under LeviLauncher 1.7.8. Read this page, then only the pages your task needs. Start with [SKILL.md](SKILL.md) when using the SDK as a skill.

## Choose your task

| Task | Read | Work in |
|---|---|---|
| Make or change a mod that uses gravity | [make-a-mod](agent/workflows/make-a-mod.md), [cpp.md](docs/api/cpp.md) | the mod's own folder |
| A mod crashes or does nothing | [debug](agent/workflows/debug.md) | the mod |
| Find a function, write a hook | [find-a-function](agent/workflows/find-a-function.md), [hooks](docs/hooks/README.md) | the mod, `tools/targets.txt` |
| Minecraft was updated | [port](agent/workflows/port-to-new-version.md) | `engine/`, `tools/targets.txt`, docs |
| Change GravityAPI itself | [how it works](docs/concepts/how-it-works.md), [CONTRIBUTING](CONTRIBUTING.md) | `runtime/`, `core/` |

## Commands

```sh
tools/new_mod.py "Name" --author Who --out ../Name   # a new mod
tools/build.sh ../Name                               # build, check, pack
tools/test.sh                                        # everything that needs no phone
GAME=libminecraftpe.so tools/bedrock_re.py --help    # look into the game
```

Variables for building: `ANDROID_NDK PRELOADER_LIB PRELOADER_SDK FMT_DIR` ([building](docs/getting-started/building.md)). If one is missing, ask the user for the file; do not take another version.

## Facts you would guess wrong

- A direction says where things **fall to**. `Up` means the ceiling is the floor.
- Units are blocks per **tick**. 0.1 is 2 blocks a second.
- Only worlds of this phone. `NotReady` in the main menu is normal.
- Zones, plates and generators of mods end with the world. Add them at `GRAVITY_EVENT_WORLD_OPENED`.
- `setGravity`, effects and dimension strength are **saved**. For something short use `overrideGravity`.
- A `gravity::Handle` that is not stored ends at once.
- Modifiers run under a lock: only arithmetic and reading.
- Other players cannot be turned.
- There is no way to add blocks, items or textures here. Do not suggest behaviour packs.
- `open()` belongs into `enable()`, not `load()`.
- `Actor` places of players are at the eyes; feet are the low side of the box.

## Rules

1. **Never invent an address, offset, slot or prototype.** Take it from `docs/hooks/` or from the library with `tools/bedrock_re.py`, and write down which.
2. **Say what you know and how:** *run on a phone*, *run in the emulator*, *read in the disassembly*, *guessed*. Do not claim a phone test unless it was actually performed. Code that compiles is not code that works.
3. Hooks: first `bind()`, then hook. Call the original. Never unhook.
4. Do not change `GRAVITYAPI_ABI`, the order of `GravityApi` or fields of its structs. Add at the end.
5. After a change: `tools/test.sh`, then `tools/build.sh`. Report what they said, with failures.
6. New behaviour of the runtime gets a test in `tests/host/` first.
7. No code or data of Minecraft into the repository. Short patterns and addresses are fine.
8. Keep the licence headers and the credit to TheRealBatu.

## Finding your way

`sdk/include/gravityapi/gravityapi.hpp` is the interface: 300 lines, read it whole. `runtime/src/Api.cpp` is behind it. `Client.cpp` walks and draws the player, `Server.cpp` does the rest. `core/src/Motion.cpp` is the walk. `tests/support/fake_game.h` shows how the game is imitated: with it you can try a change without a phone.
