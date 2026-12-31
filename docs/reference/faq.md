# Questions and problems

**`open()` returns false.** `problem()` says why. Most often GravityAPI is not imported or not for this version. Call `open()` in `enable()`, not in `load()`: in `load()` other mods may not be there yet.

**Everything answers `NotReady`.** No world of this phone is open, or GravityAPI is switched off. Wait for `GRAVITY_EVENT_WORLD_OPENED`.

**My zone does nothing.** Look at `/gravity get`: something stronger may win ([rules](../concepts/gravity-rules.md)). `/gravity zone show` draws all zones. Is `dimension` right? Does the handle still live? A handle without a name dies at the end of the line.

**The zone is gone after I left the world.** That is so. Add it at every `GRAVITY_EVENT_WORLD_OPENED`.

**The first `entitiesNear` is empty.** The list is only kept while somebody asks. Ask again a quarter of a second later, or now and then as `examples/03_mob_lift` does.

**The game hangs when I close my mod.** A listener waits for a lock that you hold during `close()`, or a modifier waits for another thread. See [threads](../concepts/threads.md).

**Can I turn my friend?** No. His own phone moves him.

**May I put GravityAPI into my package?** A `.levipack` holds one library, so no. Link to it, or send both. The licence allows sharing it.

**May I sell a mod that uses it?** Yes. Keep the licence notice if you share GravityAPI itself.

**Another version of Minecraft?** See [porting](../hooks/porting.md).
