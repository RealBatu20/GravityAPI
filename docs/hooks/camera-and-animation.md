# Camera, animations, drawing

What it took to stand on a ceiling and have it look right. Each trap cost a version of GravityClimb.

## The camera

`CameraSetup(LevelRendererPlayer*, matrices)` makes view, projection, place and frustum of a picture from one component of the camera entity. Change the component before the call, put it back after: other systems use it for the next picture.

| Renderer | |
|---|---|
| +0x61c | place |
| +0x628 | place + CameraLiquidOffset: **this one is drawn from** |
| +0xfc4 | its negative |
| +0x1100 | client; slot 0x5c0 = third person |

The view is `matrix(+0x5c) * rotation(+0x30)`; bobbing is in that matrix.

**Trap 1: the eye at the feet.** Upside down, the place the game would take is just below the ceiling: its upright box hangs around your middle, and 1.62 above that box's floor is where your feet are. So nothing of the game's idea may be left:
- place: from the simulation, never from the game's eye;
- the liquid offset belongs to the game's own camera place: overwrite +0x628 and +0xfc4 after the call;
- the shift in the matrix at +0x5c: only as much as bobbing needs;
- pose: "crawling" and "swimming" set because the upright box touches a block lower the eye to 0.4. Keep that box free of blocks and take the flags back.

## Bones

**Trap 2: the stiff body.** `InView(renderer, actor, distance, seen)` sets three bytes of the actor before every picture. `seen` is the test of the game's *upright* box against the screen. If it is false, bones are not updated, but the model may still be drawn, frozen in its last pose with its head fixed. A turned player looks at himself from places where that box is off the screen. Call the original with `seen = true` for everybody you draw somewhere else.

Legs, body and bobbing come from the components in [the list](components.md). The game writes them for somebody who stands still, so write yours at the end of the tick and again before the picture.

## Models

Most actors are drawn in a batch that knows no own matrix. Answer 0 from `BatchTake` and the actor comes through `ActorRender` alone; push a matrix around that call:

    T(feet - camera) * R * T(-feet as the game has them, relative to the camera)

`PushedMatrix` in `Engine.h` does it for the length of a scope. The caller of `MatrixPop` has to be the same thread.

**Trap 3: the leap.** When gravity turns round, the feet go from one end of the hitbox to the other in one tick. Turn body and eye about the *middle* of the body from where they were, or the picture leaps 1.2 blocks.

## Smooth pictures

Ticks come 20 times a second, pictures 60 or more. `Frame` gives the part of the tick; place, frame and eye are worked out between the last two ticks. When the simulation takes over or lets go, the last shown eye and frame run into the new ones within a tenth of a second.
