# The armies' roles

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## What an army is in the level

The game gives each of its four armies a fixed part: army 0 is the player, army 1 the computer's enemy, army 2 the
neutrals and army 3 the pirates. The engine and the scripts say it by number - `SetMoney(0, ...)`, `Flagman(0)`,
`GetVid(165, VID_COUNT0)`, `ACT_GET_ARMY == 1`. A network match has two players (armies 0 and 1), and the editor lets a
map's author make other choices (the player's side, the factions), so "army 0" and "the player" are no longer the same
question.

### The one place

`src/LocoFix/army_roles.h/.cpp` says what each army is in the running level. An army's number is its colour on the
map and nothing else; no code outside this module and its table of defaults tests an army's number (below, "No army
by its number").

| field | what it says |
|---|---|
| `control` | `Player`, `Computer` or `Nobody` |
| `player` | the player's number (0 the first; in a match the host 0, the joiner 1), -1 for an army without one |
| `ai` | how the computer plays it: `Full` (builds, attacks and guards on its own - the missions' enemy) or `Orders` (only what the map's author wrote - the original's pirates); `None` otherwise |
| `fires` | bit b: its units fire on their own at army b's |
| `answers` | bit b: its units fire back at army b's that hit them, and only then (the grudge, per object: `factions.cpp`) |
| `trains` | bit b: its units take army b's trains whatever the stance, while the level's script lets them (`SetEnemyCanAttackNeutralTrains`: the computer that builds and attacks, at nobody's trains) |
| `attacks` | bit b: its player's right click attacks army b's objects |
| `allies` | bit b: army b is on its side |
| `foes` | bit b: army b is its enemy in the goals and the score - apart from the stance |
| `captures` | the computer's army takes buildings that can be captured (a map's setting; the original's never does) |
| `endless_money`, `start_money`, `income` | the computer's army that builds and attacks pays nothing (the original), or from an account with a starting sum and an income a minute (a map's setting) |

**How an army treats another is the map author's choice, for each ordered pair** (the maintainer, 2026-12-18): A
toward B is one of three values, and B toward A is a choice of its own (`army_stance(from, to)`; `fires` and
`answers` are its bits):

| stance | A's units, left to themselves | A's player's right click |
|---|---|---|
| `Fires` (FIGHTS) | take B's units as targets on their own | attacks |
| `Answers` (ANSWERS) | fire only at those of B that attacked them (the grudge) | attacks |
| `Never` (NEVER) | never take B's as targets, whatever was hit | does not attack |

A fourth value, `Counters`, exists only on a map without a table of its own (below): the stance of the war's two
sides toward an army that only answers, as the editor's `FACTIONS` rules had it - they fire at those of it that hold a
grudge against them. `army_target_rule` turns the stance into Object_FindTarget's answer for a shooter and a
candidate. Who counts for the win and the score (`foes`) is a thing apart: with a table, the armies it FIGHTS - an
army it only answers or never fires at is no enemy to beat. What the computer's AI goes after is its behaviour, not a
stance. The level's script may still let the computer's guns take nobody's trains (`trains`): the engine keeps that
state (World flag 2) and this module alone asks it.

**Computed once, then read.** The roles are a table of `ARMY_COUNT` (4, the engine's two bits of an object's flags)
rows, computed when a level loads (`army_roles_level_loading`, from frame_limit.cpp's Level_Load wrapper, before the
level's first object) and when a match's players are known or change (`army_roles_players_changed`); a question is
an array read. Nothing is worked out per object or per frame, and no text is read while a level runs. It is the same
on every machine of a match: the local player is no part of it. A rule (who shoots, who earns, who wins) asks the
table about the object's own army; what one machine shows (its panel, its messages, what it may click) asks it about
`local_army()` (`local_army.h`: `World.army`, view only - determinism-rules.md "Simulation and view").

**What decides it**, in this order:

1. *The map's own table*, when its script has one (below).
2. *Else the original's roles* - 0 a player, 1 the computer that builds and attacks, 2 nobody's, 3 the computer on
   the author's orders (`ORIGINAL`, the one table of defaults) - with the editor's `FACTIONS` and
   `FACTIONS_PEACEFUL` where the map has them. This is kept exactly as the game and the editor's maps played before
   there was a table, the uneven parts too: without `FACTIONS` every army fires at every other but never at nobody's
   (so the neutrals' aggressive guns fire at all three, and none of them back), and a click attacks only the
   computer's enemy; with `FACTIONS` an army of `FACTIONS_PEACEFUL` (the neutrals' or the pirates' bit; the two
   sides of the original's war always fight) only answers and is fired at first only by an army against all sides,
   and the click attacks the pirates too. `foes` there is only the other side of the war (the player's: army 1), as
   those maps' goals and score were made.
3. *Who the players are*: a network match's (`mp_player_army`, mp.cpp: a player's number -> the army; today the
   host 0 -> 0, the joiner 1 -> 1), else the one player of the single game, on the first army the table gives a
   player. An army the table gives a player that no player sits on is the computer's, playing in full
   (`OPEN_SEAT`). A match differs from the single game in this only: it has no rule of its own (that no one fires
   at nobody's trains in a match follows from no army being the computer's that builds and attacks).

The player's side (`PLAYER_SIDE`, armyside.lgc) changes only the colours: the player is army 0 in the engine on
every side.

### A map's own table

Lines of the map's script, read by `army_rules_read` as the level loads. The scripts themselves never read them (the
game's compiler ends a skipped `#ifdef` at the first `#endif` inside it): they ask `ArmyRole`. No map has them yet,
and the editor does not write them yet.

```
#define ROLE_ARMY0 2          // 0 nobody, 1 a player, 2 the computer that builds and attacks, 3 the computer on the
#define ROLE_ARMY1 1          //   author's orders only. One such line makes the table; an army without a line
#define ROLE_ARMY2 0          //   keeps its original role
#define ROLE_ARMY3 3
#define ARMY_STANCE0 "-FNA"   // how army 0 treats armies 0, 1, 2 and 3, a letter each: F fights, A answers, N never
#define ARMY_STANCE1 "F-NF"   //   (any other sign, as at its own place: not said). Each way is said apart. Not
                              //   said: two armies that both have a controller fight, any other pair answers
#define ARMY_ALLIES "03"      // the pairs on one side: never, both ways, whatever their lines say
#define ROLE_CAPTURES0 1      // the computer's army 0 takes buildings that can be captured
#define ROLE_MONEY0 500       // the computer's army 0 pays from an account that starts with 500 (no line: endless)
#define ROLE_INCOME0 20       // and gets 20 a minute
```

With a table a player's click attacks what its army fights or answers, and `foes` are the armies it fights. The
first line of a name counts. An army nobody attacks and nobody has to beat - cars standing as decoration, say - is
an army nobody controls that the others treat as NEVER.

### No army by its number

`tools/test_army_numbers.py` counts the places that still tie a role to an army's number - an army compared with a
number, the flags' army bits compared, a function of an army called with a number, the engine's tests patched by
their number - in LocoFix (not in `army_roles.cpp`, where the defaults are) and in the scripts; with `--game <built
game>` in every script of `maps\script` as the game has it. `tools/army_numbers.txt` records the count of each file
of the repository: the test (in CI) fails when a file has more than its record, so a new rule asks the table. The
missions' own scripts (l01-l20) name their armies and stay as they are: they run with the original's roles.
### The scripts' questions

`maps\script\armies.lgc` (included by header.lgc, before basefunctions.lgc) declares LocoFix's functions and the
helpers the scripts use:

- `ArmyRole(army, what)` (extern 193): `what` 0 the control (`ARMYCONTROL_NOBODY` 0, `_PLAYER` 1, `_COMPUTER` 2), 1 the
  player's number, 2 the computer's way (`ARMYAI_NONE` 0, `_FULL` 1, `_ORDERS` 2), 3 the `fires` bits, 4 the `attacks`
  bits, 5 the `allies` bits, 6 the `answers` bits, 7 whether it captures, 8 its account's start (-1: the computer's
  endless money, or not set by the roles), 9 its income a minute, 10 the `foes` bits, 11 the `trains` bits; -1 for another `what`
  (armies.lgc names 0-5; the others get their names with the scripts that ask them). Any army 0-3; another number
  is nobody's;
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
during the click, so the script cannot ask "who clicked". With one player in the level that player did (`SaluteArmy`
gives the first player's army, whatever the unit, as the game gave the coin). In a match the salute is a command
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

The viewing army is `local_army()` (`World.army`: 0 alone, the local army in a match), and whose hidden objects it is
shown is a read of the table: its own army's and its allies' (`ARMY_ALLIES` on a map with a table of its own; no map
without one has allies). The match's
own patches of these tests are gone from mp.cpp. Only the drawing changes: the bars' pictures take their random numbers
from the presentation's generator (draw_random.cpp), so no step of the game differs (changes.md 403).

### Tests

`tools/test_army_roles.py` builds `tools/test_army_roles.cpp` with the module. It holds the rules as LocoFix had them
by army number before the table (may_target, the grudge, the click's enemy, the repair point's classes, the first
roles) and compares them with the table's answers for every pair of armies, every `FACTIONS_PEACEFUL` mask, the
single game and a match, every kind of shooter and target - a map without a table must play as it did; then a map's
own table (a red player, allies, an army with no enemy, the settings, seats nobody sits on) and the script's reader.

`LOCOFIX_MONEYTEST=<step>@<x>,<y>:<what><army>[;...]` (test mode, money_test.cpp; in a match the same on both
machines): at that step the mine (VID 165) nearest the point made that army's (`m`, the engine's capture), or the coin
creature nearest it clicked by that army's player (`s`: in a match a salute command of that army's machine, the way a
click goes; alone ACT 9 on it); the four armies' money to LocoFix.log (`MONEYTEST step ...`) at those steps and every
256 steps.

### Not yet

The table is whole and LocoFix's own rules ask it - who a unit fires at and the grudges, what a click attacks, the
repair point a train goes to, the exit of the car to bring, the targets' marks. Still by an army's number, each to be
moved onto the table and none to get a second answer beside it: the interface for a player of another army than 0
(a match's patches of mp.cpp, the panels), the scripts and the map's runner (income is done; messages, capture,
goals, score, hit points, reinforcements), the computer's AI (written for army 1 against army 0), the editor (which
writes no table yet), the player's side as colours (`PLAYER_SIDE`), choosing an army in a match's lobby, more than
two players. `tools/test_army_numbers.py` follows how many places are left.
