# C++ interface

`#include <gravityapi/gravityapi.hpp>`, C++20, only headers. Everything is in `namespace gravity`. Units: blocks, ticks (20 a second), blocks per tick; strength 1 is Minecraft's gravity.

## Connection

One per mod, as a member. Not copyable.

| | |
|---|---|
| `bool open(id, version = "")` | connects. id like `yourname.yourmod`: letters, digits, `. _ -`, up to 48. Call it in `enable()` |
| `void close()` | ends everything made through it. The destructor does it, too |
| `connected()`, `operator bool` | connected at all |
| `std::string problem()` | why `open()` failed, or what GravityAPI says about its state |
| `State state()`, `bool ready()` | `Waiting, Unsupported, Conflict, Disabled, NoWorld, Ready` |
| `raw()`, `client()` | the C table and connection, for what is not wrapped |

## Reading

| | |
|---|---|
| `Entity player()` | the player of this phone; 0 without a world |
| `optional<Info> gravityOf(e)` | `direction`, `strength`, `own_direction`, `own_strength`, `source`; `acting()` gives a `Direction` |
| `optional<Pose> pose()` | the player's pose, see [frames](../concepts/frames.md) |
| `vector<EntityInfo> entitiesNear(at, radius, type = "")` | nearest first, up to 256, within 64 blocks of the player. The list is kept only while somebody asks: the first call may find nothing, later ones are at most a quarter of a second old |

`EntityInfo`: `id`, `type` (`"minecraft:cow"`), `center`, `dimension`, `is_player`, `movable`.

An entity id comes from here, from events or from the game itself (`gravityapi::engine::uniqueId`). It stays the same for the life of the entity.

## One entity

| | |
|---|---|
| `Result setGravity(e, direction, strength = 1)` | his own gravity. **Saved with the world** |
| `Result resetGravity(e)` | down, 1 |
| `Handle overrideGravity(e, direction, strength = 1, ticks = -1)` | beats every field. Ends after `ticks`, or with the handle |
| `Result giveEffect(e, effect, ticks, level = 1)` | six directions, `Decrease`, `Increase`, `Reverse` (strength), `Invert` (direction). Saved |
| `Result clearEffects(e)` | |
| `Result push(e, vec)` | adds speed, world directions |

```cpp test
for (const auto &cow : api.entitiesNear(api.pose()->feet, 12, "minecraft:cow"))
    api.giveEffect(cow.id, gravity::Effect::Up, 5 * 20);
```

## Places

They work for the player, mobs and items, and end with the world.

```cpp test
gravity::Zone hall;
hall.name = "hall";                          // shown as "yourname.yourmod:hall"
hall.min = {100, 64, 100};
hall.max = {120, 80, 120};
hall.direction = gravity::Direction::North;
hall.priority = 5;
auto zone = api.addZone(hall);

hall.strength = .5;
api.updateZone(zone, hall);                  // move or change it, every tick if you like

auto plate = api.addPlate({.cell = {10, 65, 3}, .side = gravity::Direction::East, .range = 3});   // the wall east of this block pulls
auto planet = api.addGenerator({.block = {0, 100, 0}, .radius = 24, .direction = std::nullopt});  // to its centre, from every side
api.enableGenerator(planet, false);
keep(std::move(zone)), keep(std::move(plate)), keep(std::move(planet));
```

`Zone::ofBlocks(a, b)` makes a zone of whole blocks. `Plate`: `repulse`, `visible`. Up to 4096 zones, 4096 plates and 256 generators in a world.

| | |
|---|---|
| `double dimensionStrength(d)`, `Result setDimensionStrength(d, k)` | −20 to 20, saved. 0 Overworld, 1 Nether, 2 End |
| `Result command(line)` | a [/gravity](../reference/commands.md) command as the owner of the world |

## Callbacks

| | |
|---|---|
| `Handle onEvents(mask, fn)`, `Handle on(type, fn)` | see [events](events.md) |
| `Handle modify(targets, fn, priority = 0)` | `fn(ModifierContext &)` may change `direction` and `strength` of every matching entity, every tick. `Targets::LocalPlayer`, `Entities`, `All` |

```cpp test
auto calm = api.modify(gravity::Targets::LocalPlayer, [](gravity::ModifierContext &x) {
    if (x.dimension == 2) x.strength *= .4; // the End feels light
});
keep(std::move(calm));
```

`Entities` looks at everything within 64 blocks of every player. Use it only while you need it, and read [threads](../concepts/threads.md) first.

## Handle

Moves, does not copy. Its end is the end of the thing. `reset()` ends it now, `release()` gives it up without ending it (not for callbacks), `id()`, `operator bool`.

## Result

Functions that make something take a `Result *` as last argument. `textOf(r)` gives words.

| | |
|---|---|
| `Ok` | |
| `BadArgument` | not a number, out of range, a name that is taken |
| `NotReady` | no world of this phone |
| `NotFound` | no such entity, handle or connection; a handle of an earlier world |
| `NotPossible` | another player, or a mob that flies or swims |
| `TooMany` | |
| `NoApi` | `open()` failed or was not called |

## Geometry

`Vec3` with `+ - *`, `dot`, `cross`, `length`, `unit`; `vectorOf(direction)`, `directionOf(vec)`, `opposite(d)`, `nameOf(d)`, `rotate(quat, vec)`, `inverse(quat)`.
