# 3. Mobs fall up

[examples/03_mob_lift](../../examples/03_mob_lift/Mod.cpp)

Everything that walks within 10 blocks falls up for three seconds and comes down again.

```cpp test
for (const auto &mob : api.entitiesNear(api.pose()->feet, 10))
    if (mob.movable && !mob.is_player) api.overrideGravity(mob.id, gravity::Direction::Up, 1, 60).release();
```

**Why an override?** `setGravity` would be saved with the world and stay. An effect would stay for its time even if your mod is switched off. An override ends by itself, and with your mod.

**release()** gives up the handle: after 60 ticks the override is gone anyway.

**The list.** Looking for entities costs time, so GravityAPI only does it while somebody asks. The example asks every two seconds, and the first press finds a fresh list.

**Try**
- Only cows: `entitiesNear(at, 10, "minecraft:cow")`.
- Throw them instead: `api.push(mob.id, {0, 1, 0})`.
- Away from you: `(mob.center - me->feet).unit()`, then `gravity::directionOf(...)`.
