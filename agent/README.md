# Agent kit

For AI agents that write mods or look into the game, and for people who work with one.

| File | |
|---|---|
| [../AGENTS.md](../AGENTS.md) | the entry: tasks, facts, rules. Agents that know the AGENTS.md convention read it by themselves |
| [SKILL.md](SKILL.md) | the portable skill entry point; keep the SDK checkout available |
| [workflows/make-a-mod.md](workflows/make-a-mod.md) | from an idea to a package |
| [workflows/find-a-function.md](workflows/find-a-function.md) | reverse engineering, step by step |
| [workflows/port-to-new-version.md](workflows/port-to-new-version.md) | after an update of Minecraft |
| [workflows/debug.md](workflows/debug.md) | from a report to a cause |
| [checklists/before-you-answer.md](checklists/before-you-answer.md) | what to check before "done" |
| [prompts/prompts.md](prompts/prompts.md) | texts for people to paste |

The repository also provides [a root skill entry point](../SKILL.md) and [a discoverable workspace skill](../.agents/skills/gravityapi-modding/SKILL.md).

## Give your agent

1. This SDK folder.
2. The four things from [building](../docs/getting-started/building.md), if it should build.
3. `libminecraftpe.so` of your own copy, if it should look into the game. `pip install capstone numpy` and `qemu-user-static` help it.
4. After each try on the phone: `data/status.txt` of GravityAPI, the crash file, a short video if something looks wrong.
