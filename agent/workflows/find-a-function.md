# Finding a function of the game

You have `libminecraftpe.so`, 821,484 functions, no names. `export GAME=...`, then `tools/bedrock_re.py`.

**First ask:** does the interface already do it? Is it in `docs/hooks/functions.md` or `components.md`?

## Ways in

| You know | Start |
|---|---|
| a Molang query (`query.is_swimming`), an error text, a setting | `string TEXT`, then `dis` of its user |
| a kind of data ("fall distance", "swim amount") | `string --part Component`, then `component NAME`: all functions that use it |
| a virtual function | `callers ADDR` of a known one shows the table; `table ADDR 40` its neighbours |
| something near a known function | `calls` and `callers`, two steps in each direction |

A system of the entity engine is often not called directly: `callers` then says *stored at*.

## Reading

1. `calls ADDR` first: the skeleton. Then `dis`.
2. **Prototype.** Go through the first block. x0 to x7 and s0 to s7 that are read before they are written are arguments. `str x.., [x8]` or `mov x19, x8` early: the result goes to x8. Look at two callers.
3. **Offsets.** Note each `[xN, #off]` with the type of xN. Two functions that use the same offset for the same thing are proof; one is an idea.
4. **Say it in one sentence.** If you cannot, you have not understood it yet.
5. **Try to prove yourself wrong.** What would the code look like if your idea were false? Look there.

## Proving

- `sig ADDR` gives a pattern. Add the line to `tools/targets.txt`, run `tools/gen_signatures.py`.
- Run it: in `tests/emulator/test_engine.cpp` make the structures it reads, call it, compare with your own calculation. This finds wrong prototypes that reading does not.
- Write it into `docs/hooks/functions.md`, *run* or *read*.

## Hooking

Look only, first: count calls, remember the last arguments, show them in a status file. Let the user play for a minute. Then change something.

**Do not hook** functions shorter than five instructions, functions called for every block or vertex, or something whose thread you do not know.

## Traps

- `size` in `dis` can hold several small functions after each other; look for `ret`.
- Client and server run the same code with different objects. Ask on which thread you are.
- Players are placed by their eyes, mobs by their feet.
- A flag that you write on the client is overwritten by the next packet of the server.
