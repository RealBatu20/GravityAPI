# 6. An own hook

[examples/06_own_hook](../../examples/06_own_hook/Mod.cpp)

GravityAPI tells you about falls in turned gravity. In normal gravity the game walks the player and `LANDED` does not come. This example hooks the player's tick itself and shows how far you fall. It does not need the GravityAPI mod.

1. `bind(why)` checks the build of the game and every pattern. It runs in a thread that waits for the game's library.
2. `pl::memory::hook` puts the detour in and gives the original back.
3. The detour calls the original **first**, then reads: `place(player)->pos`, `->delta`, and a component by its name:

```cpp
const float *fall = static_cast<const float *>(component(player, number("FallDistanceComponent"), 4));
```

4. `disable` does not take the hook out. It sets a flag, and the detour passes on.

The `CMakeLists.txt` adds three source files of the engine layer. How to find more functions: [An own hook](../hooks/own-hook.md).

**Try**
- The highest speed: `-place(player)->delta.y * 20` blocks a second.
- Count jumps with bit 7 of `MoveInputComponent`.
