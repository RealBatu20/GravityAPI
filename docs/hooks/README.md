# Hooks: overview

`libminecraftpe.so` has 821,484 functions and no names. GravityAPI knows 54 of them, hooks 18 and calls 32.

| Page | |
|---|---|
| [Functions](functions.md) | address, prototype, meaning, how sure we are |
| [Actors and components](components.md) | what is where in memory |
| [Camera, animations, drawing](camera-and-animation.md) | the order of a picture, and three traps |
| [An own hook](own-hook.md) | with the engine layer of this SDK |
| [Moving to another version](porting.md) | when Minecraft updates |

## One tick of the player

```
client thread   InputTick     read the stick, zero it
                (the game's movement: does nothing)
                PostMove      put the place back
                LocalTick     Mover walks him; SetPlace; legs, body, status flags; events
server thread   MoveCheck     "the client is right"
                ServerTick    commands, fields, mobs (SetSpeed), damage, world file; events
```

## One picture

```
Frame          part of the tick
CameraSetup    turned view, eye at his head
InView         per actor: his bones move, even if the box the game knows is off the screen
BatchTake      per actor: turned ones are drawn alone
ActorRender    pushed matrix around the drawing
NameTag        moved to his head
```

## How a hook is placed

`pl::memory::hook(target, detour, &original, priority)` of the Preloader. Hooks of several mods form a chain. Rules that kept this mod out of trouble:

- First check the build id and every pattern, then hook. Never the other way round.
- Hook what only looks first, what acts last. If one is missing, nothing acts.
- Never remove hooks. Switched off, a detour passes on.
- A function that is one `ret` cannot be hooked: the jump would overwrite its neighbour.
- Results in x8 and s0 to s7 are part of the prototype. A wrong prototype works for a while and then does not.
