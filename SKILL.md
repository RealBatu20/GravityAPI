---
name: gravityapi-modding
description: Build, integrate, debug, or port native Minecraft Bedrock gravity mods using TheRealBatu's GravityAPI SDK for LeviLauncher Android ARM64. Use for six-direction gravity, gravity fields, events, modifiers, and verified game hooks.
---

# GravityAPI modding skill

## Locate the SDK

Find the GravityAPI checkout (the directory containing `sdk/include/gravityapi/gravityapi.hpp`, `AGENTS.md`, and `tools/build.sh`). If it is not available, clone the public repository https://github.com/RealBatu20/GravityAPI or ask for the SDK archive if repository access is unavailable. Use the target version the user requests; the included runtime targets Bedrock 1.26.71.1 ARM64 and LeviLauncher 1.7.8. Read [AGENTS.md](AGENTS.md) first.

## Select one workflow

Paths below are relative to the SDK root.

| Goal | Read first |
|---|---|
| Create a gravity-dependent mod | [make-a-mod](agent/workflows/make-a-mod.md), [C++ API](docs/api/cpp.md), [first mod](docs/getting-started/first-mod.md) |
| C integration or callbacks | [C ABI](docs/api/c.md), [events](docs/api/events.md) |
| Debug or repair | [debug](agent/workflows/debug.md), [compatibility](docs/reference/compatibility.md) |
| Find or bind native functions | [find-a-function](agent/workflows/find-a-function.md), [hook reference](docs/hooks/README.md) |
| Port to a new Bedrock version | [port workflow](agent/workflows/port-to-new-version.md), [signature validation](docs/hooks/signature_validation.json) |
| Modify GravityAPI itself | [architecture](docs/concepts/how-it-works.md), [contributing](CONTRIBUTING.md) |

## Implement

- Prefer the public C++ wrapper or C ABI over new engine hooks. Read the corresponding actual header before using any signature.
- Use `tools/new_mod.py` and the six [source examples](examples/README.md) for scaffolding. Open the API connection in enable, check readiness, retain RAII handles for the intended lifetime, and recreate transient zones on world-open events. Keep callbacks short and modifiers lock-safe; follow [threading rules](docs/concepts/threads.md).
- Gravity direction indicates where things fall. Persistent settings, temporary overrides, and ownership lifetimes are distinct.
- Gravity changes gameplay: support local singleplayer or authorized hosted worlds only. Remote players cannot be turned by this runtime, and unmodified public servers/Realms are not supported. Do not work around the runtime's version gate or world ownership checks.
- Never guess a signature, address, offset, slot or ABI layout. Verify against the exact authorized local game binary before introducing a hook or claiming a new runtime target. Do not distribute Minecraft binaries or third-party dependencies that lack redistribution permission.

## Validate and deliver

1. Read [build prerequisites](docs/getting-started/building.md). Use local NDK, Preloader and fmt inputs; keep game files local.
2. Run `tools/test.sh` and `tools/build.sh /path/to/your-mod` where the required inputs are present. For SDK changes, build without the mod path. Follow the existing packaging workflow.
3. Inspect the manifest and package, verify each reported test result, and separate host tests, emulator/disassembly evidence, and actual device behavior.
4. Use the [final checklist](agent/checklists/before-you-answer.md). Report missing prerequisites or unverified capabilities rather than promising unsupported compatibility.

The SDK is MIT; retain its copyright and third-party notices. Deliver the requested mod's source and package, not proprietary game artifacts.
