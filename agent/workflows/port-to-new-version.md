# After an update of Minecraft

People's version: [docs/hooks/porting.md](../../docs/hooks/porting.md). What an agent does in addition:

1. `GAME=<old> tools/bedrock_re.py port <new> > port.txt`. Keep the output. Count: found, not found, several.
2. For each one not found, write a line: name, neighbour used, candidate, why. Compare the skeletons (`calls`) of old and new side by side. Take a candidate only when the constants (component numbers, float values) and the number of calls agree.
3. Component numbers: search the new library for the *names* in `docs/hooks/components.md`. A name that is gone means that the data moved.
4. Offsets: for every row in `components.md`, name the function in which you looked, in both versions. Do not skip one because "it surely did not change".
5. Change `targets.txt`, `kBuild`, the texts with the version, `manifest.json` files, docs. `grep -rn "1.26.71.1"` finds them.
6. `gen_signatures.py`, `tools/test.sh` with `GAME`, `tools/build.sh`.
7. Report as a table: name, old, new, *pattern* / *by hand*, *run* / *read*. Then what the user has to try on the phone.

Never let the runtime start on a build you have not checked. Do not remove the check of the build id "to try it".
