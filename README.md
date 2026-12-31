# GravityAPI SDK 1.0.0

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Gravity in six directions for native Minecraft Bedrock mods, by **TheRealBatu**. MIT licence.

For **Minecraft 1.26.71.1 (arm64)** in **LeviLauncher 1.7.8** on Android.

```cpp test
gravity::Connection api;
api.open("yourname.yourmod", "1.0.0");
api.setGravity(api.player(), gravity::Direction::Up);          // fall to the ceiling and walk there
```

One mod, `GravityAPI`, sits in the game and does the hard part: walking, camera, animations, damage, mobs, the server's movement check. Your mod asks it through one header. Several mods can use it at the same time.

> **State:** all tests on a computer pass, including the real game's own functions in an emulator. This version has **not been run on a phone yet**.

## Showcase

![Gravity demonstration: inverted terrain in Minecraft Bedrock](assets/gravity-showcase.jpg)

*Screenshot supplied by TheRealBatu from the unfinished, unreleased Gravity mod. It demonstrates the intended gravity experience; it is not a screenshot of a verified GravityAPI 1.0.0 device test.*

## Downloads

- [GravityAPI 1.0.0 (.levipack)](dist/GravityAPI_1.0.0.levipack) — installable runtime and playable gravity demonstration.
- [Original full SDK ZIP](dist/GravityAPI_SDK_1.0.0.zip) — developer source, docs, tests and prebuilt examples as supplied.
- [All six example mods](dist/) — FlipGravity, MoonZone, MobLift, GravityHud, GravityStorm and OwnHook.
- [Source and API headers](sdk/) — use these to build your own native mods.

The standalone uploaded LeviPack matches the runtime package inside the SDK ZIP exactly. For the newest project instructions and skill entry points, clone this repository.

## What you can do

| | |
|---|---|
| Turn | the player of this phone, mobs, items: six directions, strength 0 to 20 |
| Places | zones, plates on walls, generators with a radius or as a small planet, strength per dimension |
| For a while | overrides, effects with time and level, pushes |
| Everything | modifiers: your function has the last word on every gravity, every tick |
| Know | who falls where, how strongly and why; pose, up, look, velocity; events for turning, landing, worlds |
| Go deeper | the engine layer: 54 functions of the game with checked signatures, components, an own-hook example |

## Start here

1. [Install the GravityAPI mod](docs/getting-started/install.md)
2. [Your first mod in ten minutes](docs/getting-started/first-mod.md)
3. [C++ reference](docs/api/cpp.md), [C reference](docs/api/c.md), [events](docs/api/events.md)
4. [Tutorials](docs/tutorials/README.md), one for each example
5. [How the game is hooked](docs/hooks/README.md)
6. Working with an AI agent? Start with [SKILL.md](SKILL.md), [AGENTS.md](AGENTS.md), and the [agent kit](agent/README.md).

All pages: [docs/README.md](docs/README.md).

## Folders

| Folder | What is in it |
|---|---|
| `sdk/` | **what your mod needs:** `gravityapi.hpp`, `gravityapi.h`, the CMake function |
| [`examples/`](examples/README.md) | six complete mods, from 40 lines on |
| `templates/` | the start of a new mod, used by `tools/new_mod.py` |
| `docs/` | everything to read |
| `agent/` | instructions, workflows, prompts and checklists for AI agents |
| `tools/` | build, test, new mod, signatures, looking into the game's library |
| `runtime/` | source of the GravityAPI mod |
| `engine/` | the game: functions, signatures, actors, components, blocks |
| `core/` | gravity without Minecraft: walking, fields, zones, commands |
| `tests/` | a make-believe game, and the real one in an emulator |
| `dist/` | the built mods: import the `.levipack` files |

## Use as an AI-agent skill

Clone the public SDK into your workspace:

```sh
git clone https://github.com/RealBatu20/GravityAPI.git
cd GravityAPI
```

- **Codex and compatible agents:** the repository-local skill is [`.agents/skills/gravityapi-modding/SKILL.md`](.agents/skills/gravityapi-modding/SKILL.md). Ask for `$gravityapi-modding` in a workspace containing this checkout.
- **Other assistants:** provide the repository link and ask the assistant to read [SKILL.md](SKILL.md) and [AGENTS.md](AGENTS.md), then choose the relevant workflow and API documentation. If the assistant cannot open GitHub, provide the SDK ZIP.
- **Example request:** "Use GravityAPI to make a native LeviLauncher mod that reverses the local player's gravity with a toggle. Read the skill and use the public C++ interface; build and test the result."

Agents should use the version-locked SDK, verify signatures before hooking, and report honestly which tests were run. The exact installed game and launcher build still need to be available for a runtime build and verification.

## What it cannot do

- It works in worlds that run on **your** phone. In somebody else's world their phone decides.
- Friends who join you cannot be turned: their own game moves them. Your zones do turn mobs for everybody.
- Friends see you upright beside a wall. Mobs have no path finding on walls.
- Do not install it together with **GravityClimb**: both would walk the player. GravityAPI then stays off and says so.

More in [compatibility](docs/reference/compatibility.md).

## Licence

[MIT](LICENSE), Copyright (c) 2026 TheRealBatu. Use it in free and paid mods, change it, share it; keep the notice. Parts follow other MIT mods, see [NOTICE.md](NOTICE.md).
A line of thanks in your mod is welcome: *Uses GravityAPI by TheRealBatu.*
