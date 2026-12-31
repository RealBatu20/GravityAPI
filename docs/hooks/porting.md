# Moving to another version of the game

Every update of Minecraft moves all addresses. GravityAPI then stays off until this is done. Plan an evening; an [AI agent](../../agent/workflows/port-to-new-version.md) can do most of it.

1. **Get the library** `libminecraftpe.so` (arm64) of the new version from your own copy.
2. **Look what is still there.** `GAME=old.so tools/bedrock_re.py port new.so` finds each function by its pattern. After a small update nearly all are found.
3. **Find the rest by hand.** Start from a neighbour that was found: a caller, a callee, a string, a component number (names of components rarely change).
4. **Write the new addresses** into `tools/targets.txt`, the new build id into `engine/src/Engine.cpp` (`kBuild`, and the text beside it) and into the docs.
5. **Make new patterns:** `python3 -I tools/gen_signatures.py new.so`. Every line has to say *ok*.
6. **Check the layouts.** A function can be found and still read a moved field. For each offset in [components](components.md), look at one function that uses it, in both versions.
7. **Run** `GAME=new.so tools/test.sh`. The emulator test calls the functions marked *run*.
8. **On a phone:** walk in normal gravity, `/gravity set direction up`, walk, look around in first and third person, `/gravity reset`, a zone with a mob, save and load. Read `data/status.txt`.
9. Raise the version, write it into the changelog. The ABI stays: mods made for 1.0 go on working.

One runtime for one build is on purpose. A wrong offset crashes the game or, worse, damages a world.
