# Turned players: frames, pose, camera

A turned player has an own idea of up, left and ahead. The **frame** is a quaternion that turns his directions into the world's:

```cpp test
if (const auto me = api.pose()) {
    const gravity::Vec3 above = gravity::Vec3(me->feet) + me->toWorld({0, 3, 0});  // three blocks over his head, wherever that is
    const gravity::Vec3 own = me->toOwn(me->velocity);                             // own.y: how fast he rises, for him
    use(above, own);
}
```

| Field | Meaning |
|---|---|
| `turned` | 1: GravityAPI walks him. 0: the game does; `frame` is then identity |
| `direction` | where his feet point, one of six. Changes at once |
| `up`, `frame` | what he sees. Turn smoothly, some ticks behind `direction` |
| `feet` | middle of the sole |
| `eye`, `look` | where he looks from and to |
| `velocity` | blocks per tick, world directions |
| `grounded` | stands on *his* floor |
| `width`, `height` | .6 × 1.8 upright, .6 × 1.5 sneaking; the height lies along `direction` |

Yaw and pitch of the game stay what the player swiped, measured in his frame. Do not work out a direction from them yourself: `look` has it.

**Aiming.** The game's own view direction and eye are turned as well, so breaking, placing and hitting work where the crosshair points. Blocks are placed as if you were upright.

**After a wall** you can be upright, but turned about the vertical against the game's yaw. The picture is right; GravityAPI then keeps walking you, and `turned` stays 1, until another turn undoes it or a teleport, a vehicle or a bed resets it.
