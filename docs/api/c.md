# C interface

`gravityapi.h` is C99. One table of functions, for C, for other languages, and under the C++ header. Comments in the header have the details; here is the way around.

## Getting the table

```c
#include <dlfcn.h>
#include <gravityapi/gravityapi.h>

GravityApiGetFn get = (GravityApiGetFn)dlsym(RTLD_DEFAULT, GRAVITYAPI_EXPORT);
const GravityApi *api = get ? get(GRAVITYAPI_ABI) : NULL;   /* NULL: not installed, or another ABI */

GravityClient *me = NULL;
if (api && api->connect("yourname.yourmod", "1.0.0", &me) == GRAVITY_OK)
    api->set_gravity(me, api->local_player(), GRAVITY_UP, 1.0);
```

If `dlsym(RTLD_DEFAULT, ...)` finds nothing, look for a loaded library with `libGravityAPI` in its path (`dl_iterate_phdr`), open it with `RTLD_NOLOAD` and ask there. `gravityapi.hpp` does both.

## Rules

- Set `struct_size` of every struct before a call, for reading and for writing. A newer GravityAPI then knows what you have room for.
- Check `api->struct_size` before you use a function that came after 1.0.
- `GravityHandle` 0 is no handle. An `out` pointer for a handle may be null.
- Strings in callbacks are valid during the call only.
- Answers are `GravityResult`. `GRAVITY_OK` is 0.

## Functions

| Function | |
|---|---|
| `version` | of the installed GravityAPI |
| `state`, `state_text` | `GravityState`, and words for people |
| `connect`, `disconnect` | your connection; the end takes everything of yours along |
| `local_player` | 0 without a world |
| `get_gravity` | acting and own gravity, and who decided |
| `get_pose` | the player of this phone |
| `get_entities` | returns how many there are, writes at most `capacity` |
| `set_gravity`, `reset_gravity` | own gravity; saved |
| `add_override` | beats every field, for some ticks or until removed |
| `give_effect`, `clear_effect` | −1 clears all |
| `add_velocity` | world directions |
| `add_zone`, `update_zone` | boxes |
| `add_plate` | a side of a block that pulls or pushes |
| `add_generator`, `enable_generator` | a ball of gravity; `GRAVITY_CENTER` for a small planet |
| `remove` | any handle of yours |
| `get_dimension_strength`, `set_dimension_strength` | saved |
| `add_modifier` | your function changes every gravity |
| `add_listener` | [events](events.md) by mask |
| `command` | a `/gravity` line |

## Versions

`GRAVITYAPI_ABI` rises only when old mods could break. New functions are added at the end of the table without a new ABI.
