# Which gravity wins

From weak to strong, for the player:

1. his own (`setGravity`, `/gravity set`, changer items)
2. an effect of a direction
3. the effect *invert*
4. a zone: the higher priority, then the smaller one
5. a generator: the nearest
6. plating: the nearest plate; at an inner corner the wall you walk to
7. an anchor in the hand
8. an override: the newest
9. modifiers, by priority: low numbers first, the last one has the last word

The strength is then multiplied: dimension × setting "Gravity of everything" × effects *increase*, *decrease*, *reverse*. An override replaces direction **and** strength. Below 0 a strength turns the direction round. More than 20 is cut.

Mobs follow the same list, with one difference: an own gravity counts more than a zone.

`gravityOf(e)->source` says who won: `own`, `zone "your.mod:name"`, `gravity plating`, `a gravity generator`, `override "your.mod"`, `modifier "your.mod"` and so on. For mobs it is `own` or `field`.

**At a border** the gravity of a zone, plate or generator holds on for five ticks after you left it or it was removed, so that it does not flicker. Overrides end at once.

## What can be turned

| | |
|---|---|
| The player of this phone | yes |
| Other players | no: `NotPossible`. Their game moves them |
| Walking mobs, items, arrows, falling blocks, boats, minecarts | yes |
| What flies, swims or hangs (bats, ghasts, fish, squids, shulkers, paintings), bosses | no |

## What is saved

| Saved with the world | Ends with the world, or with your mod |
|---|---|
| own gravity, effects, strength of dimensions; everything made by `/gravity` | zones, plates, generators, overrides, modifiers and listeners of mods |

So add your places again at every `GRAVITY_EVENT_WORLD_OPENED`.
