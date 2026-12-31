# Your first mod

You need the [tools for building](building.md) once. Then:

```sh
tools/new_mod.py "Rocket Boots" --author YourName --out ../RocketBoots
tools/build.sh ../RocketBoots
```

`../RocketBoots/dist/RocketBoots_1.0.0.levipack` is a complete mod with a floating button that turns your gravity up. Import it next to GravityAPI and press the button.

## What the code does

`Mod.cpp` has three parts.

**A connection**, one for your mod. The id names you in the menu and in `source` texts.

```cpp test
gravity::Connection mine;
if (!mine.open("yourname.rocketboots", "1.0.0"))
    log(mine.problem()); // GravityAPI is not installed ...
```

**Calls.** They answer with a `Result`. Outside of your own world it is `NotReady`; that is normal, not an error to shout about.

```cpp test
const gravity::Result r = api.setGravity(api.player(), gravity::Direction::Up);
if (r != gravity::Result::Ok) log(gravity::textOf(r));
```

**The end.** `close()` in `disable()` takes away every zone, override and callback. Nothing of yours stays behind, except what is saved with the world: own gravity, effects and the strength of dimensions.

## Make it boots

Jump high while a switch is on, and never fall hard: an override for two seconds, then a soft landing.

```cpp test
api.push(api.player(), {0, 1.2, 0});                                                 // off we go: blocks per tick, world directions
api.overrideGravity(api.player(), gravity::Direction::Down, .25, 40).release();     // weak gravity for 40 ticks
```

`release()` lets the override run out by itself. Without it the override would end with the handle, at the end of that line.

Next: the [tutorials](../tutorials/README.md), or the whole [C++ interface](../api/cpp.md).
