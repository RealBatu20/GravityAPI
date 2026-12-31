# 5. A gravity storm

[examples/05_gravity_storm](../../examples/05_gravity_storm/Mod.cpp)

Waves run through the world: heavy, light, and at the crest everything falls up for a moment.

```cpp test
auto waves = api.modify(gravity::Targets::All, [](gravity::ModifierContext &x) {
    x.strength *= 1 + .8 * std::sin(x.feet.x * .1); // below 0: the other way
}, 100);
keep(std::move(waves));
```

A modifier sees every gravity after all other rules, for each entity in each tick, and may change `direction` and `strength`. It knows who (`entity`, `type`, `is_local_player`), where (`feet`, `center`, `dimension`) and why (`source`).

**Be quick.** It runs under GravityAPI's lock, for up to hundreds of entities, 20 times a second. A sine is fine. A file, a lock, a log line is not.

**Priority 100** puts the storm after others, so it multiplies what they decided.

**Values from the menu** come from another thread: the example keeps the height in a `std::atomic`.

**Try**
- Only falling items: `if (std::string_view(x.type) != "minecraft:item") return;`
- A black hole: direction from `gravity::directionOf(hole - x.center)`, strength by distance. For the plain version, a generator without direction does it.
