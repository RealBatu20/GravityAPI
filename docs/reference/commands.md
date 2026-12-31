# /gravity

    /gravity [get] [targets]
    /gravity set direction <down|up|north|south|west|east> [targets]
    /gravity set strength <0-20> [targets]
    /gravity set <direction> <strength> [targets]
    /gravity rotate <left|right|forward|back|flip> [targets]
    /gravity reset [direction|strength] [targets]
    /gravity zone add <name> <x y z> <x y z> <direction> [strength] [priority]
    /gravity zone set <name> <direction|strength|priority> <value>
    /gravity zone list | show | remove <name>
    /gravity plate add [range] [attract|repulse] | set | remove | list | clear
    /gravity generator add [radius] [direction|center] | on | off | remove | list
    /gravity effect give <effect> [seconds] [level] [targets] | clear | get
    /gravity item <anchor|changer|aoe> <direction> | plating [range] [attract|repulse] | generator | potion <effect> [level]
    /gravity dimension [-20 to 20]
    /gravity mods

Targets: a player's name, `@s`, `@p`, `@a`, `@r`, `@e[type=,name=,r=,rm=,c=]`. Positions know `~`. Plates and generators use the block you look at.
Effects: down, up, north, south, west, east, decrease, increase, reverse, invert.

The words of Gravity Changer work as well: `set_base_direction`, `set_base_strength`, `set_relative_base_direction`, `randomize_base_direction`, `set_dimension_gravity_strength`, `view`.

With "Hide chat messages" on, only questions and errors answer.

## Items by name

Bedrock has no new items without packs, so an ordinary thing with a certain name is one, from an anvil or `/gravity item`:

| Name | On | Does |
|---|---|---|
| Up Gravity Anchor | anything | gravity up while it is held |
| Up Gravity Changer | anything | tap: your own gravity |
| Up Gravity Changer AOE | anything | tap: mobs and things within 3 blocks |
| Gravity Plating (Range: 3, Force: Repulse) | glow lichen, sculk vein | place it: that wall pulls or pushes |
| Gravity Generator | any block | place it: gravity for 20 blocks around |
| Potion of Up Gravity | anything | tap: 8 minutes of the effect |
