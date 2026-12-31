# Threads, locks and lifetimes

**Calls** may come from any thread. Each one takes GravityAPI's lock for a moment.

**Listeners** run on a game thread (client or server) or on GravityAPI's worker, never under the lock. Everything may be called in them. They delay the game while they run: do heavy work elsewhere. Two listeners of yours can run at the same time on different threads; guard what they share.

**Modifiers** run under the lock, for every matching entity in every tick. Only calculate. Reading (`gravityOf`, `pose`) is fine. Never wait for another thread or take a lock that another thread holds while it calls GravityAPI: both would wait forever.

**Handles** own what they made. A handle that ends takes its zone, override or callback along. Keep them as members of your mod. `release()` gives a thing up to run its course; listeners and modifiers cannot be released, because their code would be gone.

**Ending.** When `close()`, `disconnect()` or the reset of a listener returns, no callback of it runs any more. Called from inside that very callback, it returns at once and this was its last call. Do not hold a lock during `close()` that one of your listeners needs.

**The world.** Zones and the like end with it. Their handles stay valid to destroy; calls with them give `NotFound`.

**Order in your mod.** Declare the `Connection` before the handles. `close()` in `disable()`, then nothing else matters.
