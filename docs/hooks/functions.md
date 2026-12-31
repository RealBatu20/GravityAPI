# Functions

libminecraftpe.so 1.26.71.1 arm64, build id `fe42af0577971740c92ff18cd32978ef4287d824`. The library is stripped: the names are ours. Addresses count from the start of the library. Every pattern matches exactly one place ([proof](signature_validation.json)).

In code: `gravityapi::engine::call<R>(Name, args...)`, or `gFn[Name]` to hook it. `x8 T` means that the result is written to memory whose address is in register x8; the types in `Engine.h` with a destructor make the compiler do that.

**How we know:** *run* = the real function was executed in an emulator with a test; *read* = only its machine code was read.

## Hooked by GravityAPI

| Name | Address | Prototype | What | Known |
|---|---|---|---|---|
| LocalTick | `0xa4f8d0c` | `void(LocalPlayer*)` | End of the player's own tick, client thread. Walks him | read |
| ServerTick | `0xed02078` | `void(ServerPlayer*)` | Tick of each player on the server thread: commands, fields, mobs, damage | read |
| InputTick | `0x8f5a964` | `u64(system, registry*, ..)` | System over MoveInput: read stick and buttons, then zero them while the player is walked | read |
| PostMove | `0xb68a1e0` | `u64(system, ..)` | System after movement: puts the place back | read |
| PostMoveSingle | `0xb68a5c0` | `u64(system, ..)` | The same for one entity | read |
| MoveCheck | `0xb61f168` | `u64(a, client*, c, check*, e, StateVector*, g)` | Server: compares the place the client sends with its own. check +0xc allowed distance squared, +0x10 accept flag | read |
| ViewVector | `0xf5911e4` | `Vec3f(Actor*, float part)` | Direction he looks in | run |
| EyePlace | `0xc50bc9c` | `Vec3f(Actor*, float part)` | Where he looks from | run |
| Frame | `0x92ab22c` | `(self, ScreenContext*, ..)` | One picture begins; only to know the part of the tick | read |
| CameraSetup | `0xad9a6c8` | `(LevelRendererPlayer*, matrices)` | Builds everything about a picture from the camera component. Change it before, put it back after | read |
| BatchTake | `0xa0b6e90` | `u8(batch, Actor*, renderer*, u8)` | 0 = this actor is drawn alone, through ActorRender | read |
| InView | `0xa11a6b8` | `void(renderer*, Actor*, float distance, bool seen)` | Decides if the bones of a model are updated | run |
| ActorRender | `0xa0ff230` | `void(dispatcher, context, Actor*, Vec3f* camera, Vec3f* place, turn*, bool)` | Draws one actor; place is relative to the camera | read |
| NameTag | `0xa101278` | `x8 list(.., Actor*, std::string*, Vec3f camera, float ..)` | Name tags; entries of 0x88 bytes, place at +0x48 | read |
| Hurt | `0xf598b34` | `16 bytes(Actor*, source*, options, x, float)` | Damage. Cause at source +8: 2 attack, 4 choking, 5 fall, 12 void | read |
| Command | `0xec5c70c` | `u32(commands, {std::string, origin*}*, bool)` | Every typed command, on the client and on the server | read |
| UseItem | `0xf9c5bac` | `u64(GameMode*, ItemStack*, ..)` | Tap with a thing in the air. Player at mode +8 | read |
| UseItemOn | `0xf9c4d1c` | `u64(GameMode*, ItemStack*, BlockPos*, u8 face, ..)` | Tap with a thing on a block | read |

## Called by GravityAPI

| Name | Address | Prototype | What | Known |
|---|---|---|---|---|
| NoHurt | `0xf3929a8` | `16 bytes()` | The answer "no damage" | run |
| SetPlace | `0xf590224` | `void(Actor*, Vec3f const*)` | Moves him and his box at once. Players are placed by their eyes | read |
| SetSpeed | `0xf599160` | `void(Actor*, Vec3f const*)` | Blocks per tick; for players it is sent to their phones | read |
| GetScale | `0x1171aefc` | `float(actor + 8)` | Size | run |
| SetScale | `0x1171afc4` | `void(actor + 8, float)` | Size, sent to everybody | read |
| SetSize | `0xf591d68` | `void(Actor*, float width, float height)` | Hitbox before the scale | read |
| StatusFlag | `0xf58efdc` | `bool(Actor*, int)` | 1 sneaking, 3 sprinting, 32 gliding, 57 swimming, 76 sleeping, 114 crawling | run |
| NameText | `0xf2efc40` | `std::string const*(actor + 0x140, 4)` | Name tag | read |
| SourceOf | `0xf585cfc` | `BlockSource*(Actor*)` | The blocks around him | read |
| IsFlying | `0xfc268ec` | `bool(Player*)` |  | read |
| IsSpectator | `0xf5a8b04` | `bool(Actor*)` |  | read |
| EffectList | `0xf5afdcc` | `{begin, end}*(Actor*)` | Effects of 0xa0 bytes: number +0, time +4, level +0x20 | read |
| Vehicle | `0xf58c6ac` | `Actor*(Actor*)` | What he sits in | read |
| ActorType | `0xf58b9c8` | `u32(Actor*)` | 0x13f player; 0x100 marks creatures, 0x400000 projectiles | run |
| ActorInfo | `0xf58b5f8` | `info*(Actor*)` | Name of the kind at +0x60 | read |
| InterpPlace | `0xf590780` | `Vec3f(Actor*, float part)` | Place between two ticks | run |
| WorldStack | `0xa28c3f0` | `stack*(context)` | World matrices of a render context | run |
| MatrixPush | `0x119a46d8` | `x8 ref(stack*, bool)` |  | run |
| MatrixPop | `0x119a4d94` | `void(ref*)` |  | run |
| Collision | `0x103a6140` | `bool(Block*, source, BlockPos*, box*, list*, actor*)` | Appends the boxes of a block. box null = all of them | read |
| SystemText | `0xcd9a950` | `x8 packet(std::string*)` | A line for the chat; Player slot 0x728 sends it | run |
| StatusSet | `0x1171a3c8` | `void(actor + 8, int, bool)` | Sets one and marks it for sending | run |
| TextEnd | `0x9a66428` | `void(packet*)` | Destructor | run |
| DamageMake | `0xf35d428` | `void(source*, int cause, std::string*)` |  | run |
| FrameAlpha | `0x924cbc4` | `float(ScreenContext*)` | Part of the tick, 0 to 1 | read |
| CameraEntity | `0x8f7bf98` | `x8 entity(client)` | Registry +8, number +0x10, valid +0x18 | read |
| HeldItem | `0xf59ebb8` | `ItemStack*(Player*, int hand)` | 0 main, 1 off hand | read |
| TagFind | `0x11b54da0` | `CompoundTag*(tag, char const*, size_t)` | Or null | run |
| TagText | `0x11b54b18` | `std::string const*(tag, char const*, size_t)` | Empty when missing | run |
| ItemName | `0xfffcc14` | `void(ItemStack*, {string, string, bool}*)` | Gives a thing a name | run |
| ItemCopy | `0x1000aae4` | `void(empty*, ItemStack*)` |  | read |
| ItemEnd | `0x100185d4` | `void(ItemStack*)` | Destructor | read |

## Checked, not used: free for your hooks

| Name | Address | Prototype | What | Known |
|---|---|---|---|---|
| SpawnItem | `0x10460f74` | `ItemActor*(spawner, source, stack, Actor* from, Vec3f*, int)` | Drops something | read |
| Explosion | `0xfc879f8` | `ctor(self, source, Actor*, Vec3f*, float power)` |  | read |
| PickRange | `0xf9c620c` | `float(GameMode*, input*)` | Reach | read |
| DigProgress | `0xfc2d1e4` | `float(Player*, Block*)` | Share of a block dug per tick | read |
