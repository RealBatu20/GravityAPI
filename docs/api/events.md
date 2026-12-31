# Events

```cpp test
auto life = api.onEvents(GRAVITY_MASK(GRAVITY_EVENT_LANDED) | GRAVITY_MASK(GRAVITY_EVENT_CHANGED), [](const gravity::Event &e) {
    if (e.type == GRAVITY_EVENT_LANDED) log("fell " + std::to_string(e.value) + " blocks");
});
keep(std::move(life));
```

| Event | When | Fields |
|---|---|---|
| `GRAVITY_EVENT_STATE` | the [state](../getting-started/install.md) changed; up to a quarter of a second late | `value` = new state, `source` = text |
| `GRAVITY_EVENT_WORLD_OPENED` | first tick of a world of this phone, also after GravityAPI was switched on again | `entity` = the player |
| `GRAVITY_EVENT_WORLD_CLOSED` | left, or GravityAPI was switched off. Everything of mods is already gone | |
| `GRAVITY_EVENT_TICK` | after the player moved, 20 times a second | `value` = seconds since the last one, `position` = feet |
| `GRAVITY_EVENT_CHANGED` | the player's direction, strength or source; an entity's direction | `old_direction`, `direction`, `old_strength`, `strength`, `source` |
| `GRAVITY_EVENT_LANDED` | the player stands again, after a fall in turned or changed gravity | `value` = blocks fallen |
| `GRAVITY_EVENT_LEFT_GROUND` | he fell or jumped, in turned or changed gravity | |

`source` is only valid during the call. In normal gravity the game walks the player, and `LANDED` and `LEFT_GROUND` do not come.
