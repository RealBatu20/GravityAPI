# 4. Gravity on the screen

[examples/04_gravity_hud](../../examples/04_gravity_hud/Mod.cpp)

A line like `Gravity up x1.00  zone "therealbatu.moonzone:moon"  4.3 blocks/s  turned`, and the height of the last fall.

One listener takes three events, by mask:

```cpp test
auto events = api.onEvents(GRAVITY_MASK(GRAVITY_EVENT_TICK) | GRAVITY_MASK(GRAVITY_EVENT_LANDED) | GRAVITY_MASK(GRAVITY_EVENT_WORLD_CLOSED),
                           [](const gravity::Event &e) { log(e.source); });
keep(std::move(events));
```

- `TICK` comes 20 times a second. Drawing five times is enough.
- `LANDED` has the fall in `value`.
- `WORLD_CLOSED` clears the screen.

Drawing is the launcher's: `pl::modmenu::submitDrawCommands(module, commands)`. What you send stays until you send something else. Coordinates are pixels of `getHudSurfaceSize()`.

`disable` closes the connection **first**. After `close()` no listener runs, so nobody draws again after the screen was cleared.

**Try**
- An arrow that shows down: `pose->toOwn({0, -1, 0})` in the player's directions.
- A sound or a toast at falls over 20 blocks.
