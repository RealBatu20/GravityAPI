# From an idea to a package

1. **Say the idea in the words of the interface.** Who is turned: the player, mobs, a place? For how long? Who starts it: a button, a switch, an event?

   | The idea | Use |
   |---|---|
   | "I fall up" and it stays | `setGravity` |
   | for some seconds | `overrideGravity` with ticks |
   | like a potion, with level | `giveEffect` |
   | in this room | `addZone` |
   | on this wall | `addPlate` |
   | a planet | `addGenerator`, direction `nullopt` |
   | everywhere, depending on something | `modify` |
   | the whole Nether | `setDimensionStrength`, or a modifier if it must not be saved |
   | throw something | `push` |
   | react to a fall | `GRAVITY_EVENT_LANDED` |

   Not possible: turning friends, foreign servers, new blocks or items. Say so before you write code, and offer what comes nearest.

2. **Start from the template:** `tools/new_mod.py`. Look at the example that is nearest.
3. **Write it.** Connect in `enable`. Handles are members, after the connection. Buttons: `pl::modmenu::ButtonBuilder`, no own background or size.
4. **Think of the four bad moments:** no GravityAPI; no world; world left while it runs; mod switched off while the player hangs on the ceiling.
5. **Build:** `tools/build.sh <folder>`. No warnings.
6. **Test what can be tested.** Arithmetic goes into a function without Minecraft and gets a small test. Behaviour can be tried in the make-believe game: see `tests/host/test_api.cpp`.
7. **Hand over:** the `.levipack`, what it does in two sentences, what to try on the phone in order, what you could not test.
