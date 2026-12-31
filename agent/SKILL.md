---
name: gravityapi-modding
description: Write, fix and port native Minecraft Bedrock mods that use the GravityAPI SDK (LeviLauncher, Android arm64) - gravity directions, zones, overrides, modifiers, hooks and reverse engineering of libminecraftpe.so.
---
# GravityAPI modding

Needs the GravityAPI SDK folder. Find it (it holds `sdk/include/gravityapi/gravityapi.hpp`) and read its `AGENTS.md` first; paths below start there.

1. **What is it?** A mod that uses gravity: `agent/workflows/make-a-mod.md`. A problem: `agent/workflows/debug.md`. A function of the game: `agent/workflows/find-a-function.md`. A new version of Minecraft: `agent/workflows/port-to-new-version.md`.
2. **Interface before engine.** If `docs/api/cpp.md` can do it, do not hook.
3. **Never invent** addresses, offsets, slots or prototypes.
4. **Build and test** with `tools/build.sh` and `tools/test.sh`.
5. **Tell the truth** about what ran where. Do not claim a phone test unless it was actually performed.
6. End with `agent/checklists/before-you-answer.md`.
