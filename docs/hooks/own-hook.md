# An own hook

The engine layer is source: `engine/` and three files of `core/`. Your mod compiles them in and does not need the GravityAPI mod. [examples/06_own_hook](../../examples/06_own_hook/Mod.cpp) is complete; here are the steps.

**1. Bind.** Checks the build and all patterns and fills `gFn`.

```cpp
std::string why;
if (!gravityapi::engine::bind(why)) return; // "libminecraftpe.so is not loaded": try again later. Anything else: never hook
```

`enable()` runs before the game's library is loaded, so try again from a thread, every 50 ms.

**2. Hook.**

```cpp
void (*original)(gravityapi::engine::Actor *);
void detour(gravityapi::engine::Actor *player) { original(player); /* yours */ }

pl::memory::hook((void *)gFn[LocalTick], (void *)&detour, (void **)&original, pl::memory::HookPriority::Normal);
```

**3. Read.** `place(a)`, `box(a)`, `turn(a)`, `level(a)`, `uniqueId(a)`, `kindOf(a)`, `component(a, number("Name"), size)`, `slot<R>(object, offset, args...)`, `field<T>(object, offset)`. For blocks: `Blocks b; b.use(call<void *>(SourceOf, a));` then `b.block(pos)`, `b.kind(pos)`, `b.ray(from, dir, far)`.

## A function that is not in the list

1. Find it: [tools/bedrock_re.py](../../tools/bedrock_re.py) with `string`, `component`, `callers`, `calls`, `dis`.
2. Work out the prototype: which of x0 to x7 and s0 to s7 are read before they are written, whether x8 is stored to, what the callers put in and take out.
3. Add a line to `tools/targets.txt`, run `python3 -I tools/gen_signatures.py "$GAME"` (about four minutes). It fails when a pattern is not unique.
4. Try it without a phone: `tests/emulator/test_engine.cpp` loads the real library in a second and calls functions of it with structures you fill in.
5. Add it to [functions.md](functions.md). `tools/check_docs.py` compares.

## Together with GravityAPI

Take the entity id with `uniqueId(actor)` and give it to `gravity::Connection`. On the server thread GravityAPI can check any entity; from other threads only those it has seen.
