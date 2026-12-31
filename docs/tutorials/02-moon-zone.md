# 2. A piece of moon

[examples/02_moon_zone](../../examples/02_moon_zone/Mod.cpp)

A press makes the 33 blocks around you a place of a sixth of the gravity, the next press takes it away. Mobs and dropped items jump like you.

```cpp test
const auto me = api.pose();
if (!me) return;
gravity::Zone z;
z.name = "moon";
z.dimension = me->dimension;
z.min = gravity::Vec3(me->feet) - gravity::Vec3(16.5, 16.5, 16.5);
z.max = gravity::Vec3(me->feet) + gravity::Vec3(16.5, 16.5, 16.5);
z.strength = 1 / 6.;
gravity::Handle zone = api.addZone(z);
keep(std::move(zone));
```

**The handle is the zone.** `mZone.reset()` ends it. If you forget to store the handle, the zone ends at the semicolon; the compiler warns you.

**Worlds.** A zone ends with its world. The example listens to `WORLD_CLOSED` and drops the old handle, so the button starts fresh in the next one. A place that should always be there belongs into `WORLD_OPENED` instead.

**Two threads.** The button runs on the launcher's thread, the event on GravityAPI's or the game's. One mutex guards the handle. It is safe to call GravityAPI while holding it, because no *listener* runs under GravityAPI's lock.

**Try**
- See it: `/gravity zone show`.
- Let the zone follow you: in `GRAVITY_EVENT_TICK`, `updateZone` with new corners.
- A tower in which you fall up: `direction = Up`, strength 1.
