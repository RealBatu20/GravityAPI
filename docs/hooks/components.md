# Actors and components

## Actor

| Offset | |
|---|---|
| +0x10, +0x18 | registry, number of the entity in it (entt) |
| +0x1f0 | Level |
| +0x230 | StateVector*: place, place before, speed (three floats each). For players the place is at the eyes |
| +0x238 | box*: low and high corner. **Feet = box low y** |
| +0x240 | turn*: pitch, yaw, pitch before, yaw before |
| +0x366 to +0x368 | in view; bones; effects. See [animations](camera-and-animation.md) |

| Slot | |
|---|---|
| 0x178 | `bool alive()` |
| 0x278 | Player: put a thing into the hand and tell everybody |
| 0x360 | AnimationComponent*; +0x100 of its part at +0x70 is the distance to the camera |
| 0x728 | ServerPlayer: send a packet |

Level slot 0x1f8 `(level, i64 id, bool)` finds an actor by its unique id. Server and client have separate Levels and separate actors with the same ids.

## BlockSource

| Slot | |
|---|---|
| 0x10 | `Block*(BlockPos*)` |
| 0x28 | the extra block: water in a fence |
| 0x98 | number of the dimension |
| 0xf0 | entities in a box |

Block: type +0x68, friction +0xb0. Block type: name (HashedString) +0xd0.

## Components

The number of a component is the FNV-1a hash of its type's name: `number("FallDistanceComponent")` is `0xce6b34f6`. In code: `component(actor, number, size)` gives a pointer or null.

| Number | Name | Layout |
|---|---|---|
| `0x18f957af` | unique id | i64 |
| `0xfc0dbbb5` | RuntimeIDComponent | u64, the same on client and server |
| `0x018b1887` | MoveInputComponent | bits +0: 0 sneak, 7 jump, 13 to 16 directions, 3 and 17 up, 2 and 18 down; +0x24 left, +0x28 ahead |
| `0xce6b34f6` | FallDistanceComponent | float |
| `0x75df36b7` | ActorRotationComponent | pitch, yaw, before, before |
| `0xbabe7211` | head yaw | now, before |
| `0xd7f64bba` | MobBodyRotationComponent | now, before |
| `0xda4b8efd` | walk animation, 0x14 bytes | +4 speed before, +8 speed, +0xc position |
| `0xcf59bfcf` | WalkDistComponent | now, before |
| `0x21ab4526` | PlayerBobComponent | now, before |
| `0xcf19787c` | SwimAmountComponent | now, before: how far he lies down |
| `0xc67426f3` | ActorDataFlagComponent | bits of StatusFlag |
| `0x5acd5a3e` | size as defined | scale, width, height |
| `0x4f6047c7` | MinecraftCamera::CameraComponent, 0x120 bytes | quaternion +0x30, place +0x40, field of view +0x50, near +0x54, far +0x58, matrix after the view +0x5c |
| `0x94f91476` | MinecraftCamera::CameraLiquidOffsetComponent | float: lifts the place that is drawn from |

Find more with `tools/bedrock_re.py string --part Component` and `component NAME`.

## Reading a component by hand

Registry +0x38 buckets, +0x50 nodes of 32 bytes (next, number, pool). Pool +8 sparse pages of 2048 u32, +0x50 pages of 128 values. `Engine.cpp` does it in 25 lines, without calling the game.

## ItemStack, 0x98 bytes

+8 weak pointer to the item (name at +0xf0), +0x10 user data, +0x22 count. Custom name: `display.Name` in the user data.
