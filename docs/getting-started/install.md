# Install

1. Take `GravityAPI_1.0.0.levipack` from `dist/`.
2. In LeviLauncher, import it as a mod for Minecraft **1.26.71.1** (arm64).
3. Start the game and open a world of your own. Mod Menu > **GravityAPI** has to say **Ready.**

The page shows the mods that use it. By itself GravityAPI only adds the command `/gravity`: try `/gravity set direction up`, then `/gravity reset`.

## For players of your mod

They need both packages: GravityAPI and yours. The launcher has no list of dependencies, so say it in your description. Without GravityAPI your mod still loads, `open()` returns false and `problem()` has a sentence you can show.

## What the state means

| State | What to do |
|---|---|
| Waiting for the game. | Only during the start. |
| This is not Minecraft 1.26.71.1 (arm64) | Another build of the game. Nothing was hooked. |
| GravityClimb is installed, too. | Use one of the two. |
| Switched off. | Turn the switch of GravityAPI on. |
| No world of this phone is open. | You are in the menu or in somebody else's world. |
| Ready. | |

If something is wrong: `data/status.txt` in the mod's folder tells what GravityAPI sees.
