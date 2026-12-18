# The armies' roles

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## What an army is in the level

The game gives each of its four armies a fixed part: army 0 is the player, army 1 the computer's enemy, army 2 the
neutrals and army 3 the pirates. The engine and the scripts say it by number - `SetMoney(0, ...)`, `Flagman(0)`,
`GetVid(165, VID_COUNT0)`, `ACT_GET_ARMY == 1`. A network match has two players (armies 0 and 1), and the editor lets a
map's author make other choices (the player's side, the factions), so "army 0" and "the player" are no longer the same
question.

### The one place

`src/LocoFix/army_roles.h/.cpp` says what each army is in the running level:

| field | what it says |
|---|---|
| `control` | `Player`, `Computer` or `Nobody` |
| `player` | the player's number (0 the first; in a match the host 0, the joiner 1), -1 for an army without one |
| `ai` | how the computer plays it: `Full` (builds, attacks and guards on its own - the missions' enemy, on endless money) or `Orders` (only what the map's author wrote - the pirates); `None` otherwise |
| `fires` | bit b: its units fire on their own at army b's |
| `attacks` | bit b: its player's right click attacks army b's objects (and the neutrals' trains, per object) |
| `allies` | bit b: army b is on its side (no level has allies yet) |

It is derived at each call from what the level has, and it is the same on every machine of a match: the local player
is no part of it. A rule (who shoots, who earns, who wins) asks it; what one machine shows (its panel, its messages,
what it may click) asks `World.army`, the local player's army (determinism-rules.md "Simulation and view").

The order: a network match's players (`mp_player_army`, mp.cpp: a list of player number -> army, today host 0 -> 0,
joiner 1 -> 1), then the map's `FACTIONS` and `FACTIONS_PEACEFUL` (factions.cpp), then the original rules as the
default. The default keeps the original's uneven parts: army 0's guns fire at army 3 on their own, but its click
attacks only army 1 (army 3 too with `FACTIONS`); the neutrals' aggressive guns fire at every other army. An army of
`FACTIONS_PEACEFUL` (2 or 3) fires at no one on its own, only back at whoever hit it (the grudge, per object). The
player's side (`PLAYER_SIDE`, armyside.lgc) changes only colours: the player is army 0 in the engine on every side.

`tools/test_army_roles.py` builds `tools/test_army_roles.cpp` with the module and checks the table of the single game,
of `FACTIONS` with the neutrals or the pirates peaceful, and of a match.

### Who answers a hit

"Answers only whoever attacks it" has one place: `note_hit` in `factions.cpp`, called before each damage of an
explosion. It is the only code that makes a grudge, and `may_target` (Object_FindTarget's army test) only reads it.
Two questions meet there:

- the armies': does the army of the object hit answer the army of the shell at all - today `peaceful()`, the map's
  `FACTIONS_PEACEFUL`. The table of each pair of armies (FIGHTS / ANSWERS / NEVER, to come with the roles' next steps)
  answers this one in its place, from `army_roles`;
- the object's: can it answer - `can_answer`: it has a weapon, its own or its turret's (the same test by which
  Object_FindTarget gives a shooter no target at all). One that cannot takes no grudge, so no hit makes it a target:
  not a stray shell beside a fight, not a hit aimed at it. This one stays as it is under any table.

So a car of crates, a locomotive or a building of an army that only answers is left alone by the other armies' guns
for the whole level (it still takes the damage of an explosion beside it), while an armed one, and every armed one of
its army that sees the hit, answers that army and is fought by it, as before. A train of both kinds: its combat cars
are fought, its other cars are not aimed at - the original fired at no neutral on its own at all - but 32 px from a
combat car they take the splash of the shells meant for it (in the rig the car coupled to it lost 65 of 100 hit
points before the combat car was gone, the next 20; nothing was fired at them after). What needs no grudge is
unchanged: an order to attack (a player's right click, a script's `ACT_ATTACK`: the goal is given to the turrets,
Engine_SetTrainCommand), NEUTRAL TRAINS at FIRES, an army in a fight with every side, a weapon of flag 0x80, the money
crate. An armed object told never to fire (the editor's IT FIRES: NEVER) still takes its grudge and is fought, as
before. Before 2026-12-18 every object hit took a grudge: yellow cars standing as decoration beside a fight were
destroyed by the side whose shell had touched them (changes.md 399).

`tools/test_factions.py` builds `tools/test_factions.cpp` with `factions.cpp` itself (objects made of the engine's
fields; the world and the unit list are the test's own, `FACTIONS_TEST`) and checks each pair of armies, armed and
unarmed, hit and not, under each setting, and that nothing else gives a grudge.

### The scripts' questions

`maps\script\armies.lgc` (included by header.lgc, before basefunctions.lgc) declares LocoFix's functions and the
helpers the scripts use:

- `ArmyRole(army, what)` (extern 193): `what` 0 the control (`ARMYCONTROL_NOBODY` 0, `_PLAYER` 1, `_COMPUTER` 2), 1 the
  player's number, 2 the computer's way (`ARMYAI_NONE` 0, `_FULL` 1, `_ORDERS` 2), 3 the `fires` bits, 4 the `attacks`
  bits, 5 the `allies` bits; -1 for another `what`. Any army 0-3; another number is nobody's;
- `PlayerArmy(player)` (194): the army of a player's number, -1;
- `SaluteArmy(unit)` (195): the army whose player made the unit salute (below);
- `ArmyIsPlayer(army)`, `ArmyIsFullAI(army)`, `ArmyAddMoney(army, n)`: money only into an army with a player - the
  computer's full AI builds on endless money, the neutrals and the pirates buy nothing.

The scripts never read role defines of their own: the game's compiler ends a skipped `#ifdef` at the first `#endif`
inside it, so a role is a run-time call.

### Money

Every place where the game gives or takes money goes by the army that did it and through the roles:

| place | the original | now |
|---|---|---|
| a mine's income (gametact.lgc, every `FACTORY_MONEY` s) | army 0 by its mines | `MineIncome`: each player's army by the mines it holds |
| a flying creature's or a polar bear's coin (ai_default_event.lgc, F268/416/422/511-514 `_9`, the salute after a click) | army 0, whoever clicked | `AddDenguOf(unit)`: the army whose player clicked it |
| the money crate (F169_8) | army 0; a match: the taking army | the taking army when it is a player's; a player's or the full AI's train takes it, as before |
| the map's money (InitDefault, `MONEY`) | army 0 | each player's army |
| the map's unit limits (InitDefault, `LIMITxx`) | army 0 | each player's army (`PlayersUnitLimit`) |
| a match's start money (pvp_tact.lgc `PvpInit`) | armies 0 and 1 | each player's army |
| the enemy's endless money (ai_events.lgc `DepoFree`) | army 1 | the depot's army when it is the full AI's |
| an editor arrival "THE PLAYER PAYS" (the runner, editor_mission.cpp) | army 0 | `ArrivalPayer`: the arriving army when it is a player's, else the first player |
| the runner's condition 8, "the player has n money" | army 0 | the first player (an arrival asks its payer) |
| the cheat key of money (dokeys.lgc; no cheats in a match) | army 0 | the first player |
| the factory (Depo_AddToQueue, Depo_RemoveFromQueue, Depo_ReplaceInQueue, engine) | the factory's army | unchanged |

A map's script keeps its runner until it is saved again in the editor, so an editor map saved before pays its arrivals
as it did. Left as they are (read only, or the plan's later steps): the end screen's score (menuend.lgc
`GetMoney(0)/10`, `IsNoDepo`: the single game's end only), missions 4 and 6 (l04.lgc, l06.lgc: their own player's
money), the difficulty's hit points by army (InitDefault).

Nothing in the game shows money flying up or plays a sound when it comes: the only view of money is the state bar's
plate, which shows the local player's (`World.army`'s Player).

### The salute's army

A click on a unit sends it ACT 9 (Player_HandleInput 0x43211d); its script handler `F<vid>_9` runs later, in the
unit's update (Object_Update, at the salute animation's first frame - every frame for a VID with flag 0x10), not
during the click, so the script cannot ask "who clicked". In the single game the one player did (`SaluteArmy` gives
the first player's army, whatever the unit, as the game gave the coin). In a match the salute is a command
(lockstep-design.md "Commands"); as mp.cpp runs it - the same step on both machines - it notes the unit, its creation
time (an address used again is another object) and the command's army (`note_salute`, the newest 256 kept, cleared at a
level's start), and `SaluteArmy` answers from that note: -1 for a unit no player clicked. The note is not used up when
read, as the handler may run more than once for one salute.

### The factory panel's limits

Player_CanBuild (0x432390) counted the units queued in army 0's factories for a player of any army (0x432417 `test
ch,0xc`), so a red player's panel greyed its entries by green's queues, and depot_rows.cpp's "used of the limit" did
the same. unit_limit.cpp now has it count the player's own army's factories (a call in place of the test, the flags
for the jump as before), and depot_rows.cpp counts likewise. Only the panel's look: a match's test of an order is
mp.cpp's `within_limits`, by army.

### What a player sees

Unit_Draw (0x44c240, the drawing method of the units' classes) draws a unit's info only when World_ShowsUnitInfo
(0x41e8b0) lets it: with the key I (World flag 0x400) every unit, else the one under the player's cursor (the player's
+0x24; a unit selected by a click shows nothing more once the cursor leaves it). The info: the health bar (VID 462 by
Object_GetHp255; nothing for an object without hit points - a fort, a mine; the factory's and the repair point's, VIDs
102 and 104, the wide one), the second bar (the ammunition, VID 461 by Unit_GetAmmo255; the factory's progress), the
unit's number (+0x84) and the activity point (Unit_GetBehaveIndicator, a car of class 0x15). The original drew nothing
for armies 2 and 3, the bars for army 1, the number and the point for army 0 alone, and hid army 1's hidden objects
(VID flag 0x20000, a mine on the rails). unit_info.cpp, in every game:

| | the viewing player's army | another army (any of 0-3) |
|---|---|---|
| health and second bar | yes | yes (before: army 1 only; 2 and 3 nothing) |
| number, activity point | yes | no (they are the player's orders; the game never showed another's) |
| a hidden object | yes | only an ally's (`army_sees_hidden`) |

The viewing army is `World.army` (0 alone, the local army in a match: mp.cpp sets it at the level's start); the match's
own patches of these tests are gone from mp.cpp. Only the drawing changes: the bars' pictures take their random numbers
from the presentation's generator (draw_random.cpp), so no step of the game differs (changes.md 403).

### Tests

`LOCOFIX_MONEYTEST=<step>@<x>,<y>:<what><army>[;...]` (test mode, money_test.cpp; in a match the same on both
machines): at that step the mine (VID 165) nearest the point made that army's (`m`, the engine's capture), or the coin
creature nearest it clicked by that army's player (`s`: in a match a salute command of that army's machine, the way a
click goes; alone ACT 9 on it); the four armies' money to LocoFix.log (`MONEYTEST step ...`) at those steps and every
256 steps.

### Not yet

The roles' other questions - orders, the AI's targets, capture, win and lose, colours and panels for any army, a third
and fourth player - are a plan of their own (outside this repository); the module's interface is made so that they
ask it without changing it.
