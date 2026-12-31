# Contributing

- `tools/test.sh` has to pass. A bug gets a test in `tests/host/test_runtime.cpp` or `test_api.cpp` first.
- The C interface only grows: new functions go to the end of `GravityApi`, new fields to the end of a struct. Changing or removing something raises `GRAVITYAPI_ABI`.
- A new game function goes into `tools/targets.txt`; run `tools/gen_signatures.py`, and add it to `docs/hooks/functions.md` with how you know it: *run* in the emulator or *read* in the disassembly.
- Code: C++20, short functions, comments that say why. No data or code of Minecraft.
- By sending a change you put it under the MIT licence of this project.
