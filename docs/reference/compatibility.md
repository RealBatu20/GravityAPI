# Compatibility and limits

| | |
|---|---|
| Minecraft | 1.26.71.1 arm64-v8a, build id `fe42af0577971740c92ff18cd32978ef4287d824`. Any other build: GravityAPI stays off |
| LeviLauncher | 1.7.8, Preloader SDK `cc08b40a31471d3e2dedb267f5f17b28da2b0604`, Mod Menu V2 |
| Android | 9 (API 28) or newer, 16 KiB pages |
| Worlds | single player and worlds you host. Not servers, Realms or a friend's world |

**Limits**
- Other players cannot be turned. They see you upright beside a wall.
- The hitbox others can hit stays upright.
- Mobs fall to walls and ceilings and stand there, but have no path finding.
- Blocks are placed as if you were upright.
- Mobs that fly or swim, bosses and shulkers keep their gravity.

**Other mods**
- **GravityClimb** has its own copy of this simulation. GravityAPI sees `libGravityClimb` and stays off.
- Mods that hook the same functions work together if they call the original; the launcher chains hooks. GravityAPI skips the first 20 bytes when it checks a pattern, because another mod's hook may be there.
- Mods that move the camera inside `CameraSetup` (free cameras, ragdoll views): the one that runs last wins.

**What has been tested**
- On a computer: over 270,000 checks of the movement, the whole runtime in a make-believe game, the interface with several threads (address, undefined and thread sanitizers).
- In an emulator with the real library: actors, components, view, eye, matrices, status flags, names of items, damage, the flags that let bones move.
- Only read in the disassembly: the hooks as a whole, the server's movement check, setting speed and place, use of items.
- **On a phone: this version not yet.** The code comes from GravityClimb, whose 1.0 and 1.1/1.2 ran on the author's phone; the camera and animation fixes in here were made after those reports.
