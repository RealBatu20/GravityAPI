# How it works

```
your mod ──┐                     ┌─ client thread: walks the player, writes place, legs, body
your mod ──┼─ GravityApi table ──┤─ server thread: fields, mobs, damage, /gravity, world file
/gravity ──┘   (one lock)        └─ drawing: camera, turned models, name tags
```

**The game knows one gravity: down.** While your gravity is normal, GravityAPI touches nothing. As soon as it is not:

1. The game's input for walking is read and set to zero. Its own movement stands still.
2. `Mover` (in `core/`) walks, jumps and falls with the rules of Java Edition, in a frame whose *y* is your up. It asks the game only for blocks.
3. The result is put into the game after its own movement. The server part of the game, which would send you back, is told that the place is right.
4. The game thinks you stand upright. It gets an upright box around your middle that touches no block, so it does not push, choke or make you crawl.
5. Camera, view direction and eye are turned. Legs, body and view bobbing are worked out in your frame and handed to the game's own animations.
6. When you are upright again on a floor, the game takes over.

**Mobs and items** are not simulated. They get a push every tick that cancels the game's gravity and pulls the other way, and are drawn turned.

**Finding it.** The launcher loads all mods before it enables the first one. `gravityapi.hpp` looks for `GravityAPI_Get` in the loaded libraries and asks for ABI 1. There is no link-time dependency, so a mod with GravityAPI missing still starts.

**Safety.** Before the first hook, the build id of the game and a pattern for each of 54 functions are compared. One difference and nothing is hooked.
