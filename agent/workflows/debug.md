# From a report to a cause

1. **Get facts.** Version of the mod, `data/status.txt` of GravityAPI (written every five seconds), crash file, video. Ask for what is missing, once, with the exact path.
2. **Read status.txt from the top.**

   | Line | Says |
   |---|---|
   | `state:` | not *Ready.*: nothing else matters |
   | `hook X: FAILED` | another mod or another build |
   | `moved by the mod:` | who walks: GravityAPI or the game |
   | `gravity: up x1.00 by ...` | who decides |
   | `last probe:` | why he stands or does not stand on something |
   | `crawling:`, `poses put right:` | the game's box touches blocks |
   | `eye: 1.32 of 1.32`, `view straight:` | the camera; `shift by the game` over 0.2 is a clue |
   | `mod:` lines | is the mod connected at all |

3. **Name two causes**, not one. Which fact would be different?
4. **Repeat it** in `tests/support/fake_game.h`: put the player there, press the same, look at the numbers. A bug you can repeat is half solved.
5. **Fix the cause**, keep the test.
6. If you cannot repeat it: say so, name the most likely cause as *likely*, and add a line to the status file that will decide it next time.

**Crashes.** The address in `libGravityAPI.so` belongs to the unstripped library in `build/android`: `llvm-symbolizer -e <file> <address>`. An address in `libminecraftpe.so`: `bedrock_re.py dis`. A crash in the game right after a hook of yours: suspect the prototype (x8, float registers) before anything else.

**"Nothing happens"** in a mod that uses the interface: the handle died, the wrong dimension, something stronger wins, no world, `Result` not looked at. In this order.
