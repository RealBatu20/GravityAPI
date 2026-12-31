# 1. A button that flips you

[examples/01_flip_gravity](../../examples/01_flip_gravity/Mod.cpp), about 40 lines.

A LeviLauncher mod is a class with `load`, `enable`, `disable`, `unload` and one `PL_REGISTER_MOD`. In `enable` the mod connects, registers a page in the Mod Menu and a floating button.

The press of the button:

```cpp test
const auto now = api.gravityOf(api.player());
if (!now) { log(api.problem()); return; }                      // no world of this phone
api.setGravity(api.player(), gravity::opposite(static_cast<gravity::Direction>(now->own_direction)), now->own_strength);
```

It turns `own_direction`, not `direction`. In a zone the two differ, and turning the zone's direction into your own would surprise you when you leave it.

**The switch** of the page gives normal gravity back. **disable** does the same and closes. Own gravity is saved with the world: a mod that leaves without putting it back leaves the player on the ceiling.

**Try**
- Every press turns to the next of six directions: `(own_direction + 1) % 6`.
- A second button for `.25` strength.
