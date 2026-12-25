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
#define ARMY_STANCE0 "-FNA"   // how army 0 treats armies 0, 1, 2 and 3: exactly four signs, each one of F fights,
#define ARMY_STANCE1 "F-NF"   //   A answers, N never, - not said (its own place: any of them). Each way is said
                              //   apart. Not said: two armies that both have a controller fight, any other answers
#define ARMY_ALLIES "03"      // the sides: each group of digits is one side ("012": three armies on one, "01 23":
                              //   two sides) - never, both ways, whatever their lines say, their trains too
#define ROLE_CAPTURES0 1      // the computer's army 0 takes buildings that can be captured
#define ROLE_MONEY0 500       // the computer's army 0 pays from an account that starts with 500 (no line: endless)
#define ROLE_INCOME0 20       // and gets 20 a minute
```

With a table a player's click attacks what its army fights or answers, and `foes` are the armies it fights. An army
nobody attacks and nobody has to beat - cars standing as decoration, say - is an army nobody controls that the others
treat as NEVER: no gun takes it, no click attacks it, its trains neither (the script's
`SetEnemyCanAttackNeutralTrains` does not reach an army the table says NEVER about).

What the reader takes, and what it does with anything else:

- A line is `#define <NAME> <value>` at the line's start, the value alone after it (a `//` comment may follow). The
  **first** line of a name counts, as the editor writes each once - also when it is refused: a later line never
  stands in for it.
- A line whose value is anything else is **not read at all** and the level plays as if it were not there: a stance
  with another sign than `- F A N` or not exactly four of them, a role's number that is none, a number with text
  after it, a list of sides that names an army twice, a side of one army, an army's number that is none. Each such
  line is said in `logs\LocoFix.log` ("armies: <map> - not read, a value outside what the table takes: line 12:
  ..."), and `ArmyMapRules::refused` holds them for the editor to show.
- A table gives at least one army to a player (an army without a line keeps its original role). One that gives none
  is refused whole - the level would have no one at its mouse - and the map plays with the original roles.
- A line in a `/* */` comment or after `//` is not read. A line inside an `#ifdef` **is** read, whatever the
  condition: the reader does not follow conditions (neither did `FACTIONS`); the editor writes its lines outside
  every condition.
- The game's own compiler reads the same file, and it knows no `?`: one between a script's words - also in a
  skipped `#ifdef` - ends the game at once with "? not supported in this version" (`Script_SkipSpace`, 0x439040).
  It does not look for one inside a text in quotes, so a table's line is not where that happens: a map written by
  hand with `#define ARMY_STANCE1 "F?AN"` starts, the line is refused like any other with a sign outside
  `- F A N` and said in the log, and that army keeps what it has without the line (shown in the test rig,
  changes.md 405). Inside an `#ifdef` that is skipped the quotes are no shelter: the compiler's walk over what it
  skips does not know them, and the same line there stops the map before it starts - the custom maps page says
  "The map's script does not compile: ... line 22: ?: not supported in this version" and the level does not load
  (shown in the test rig on CLIFFWOOD, changes.md 406). The table's signs hold no `?`, so nothing the editor
  writes can meet the compiler's rule in either place.

### No army by its number

That is the aim, not yet the state: the engine, the scripts, the editor and parts of LocoFix still test an army's
number. `tools/test_army_numbers.py` counts those places in LocoFix (not in `army_roles.cpp`, where the defaults are)
and in the scripts; with `--game <built game>` in every script of `maps\script` as the game has it.
`tools/army_numbers.txt` records the count of each file: the test (in CI) fails when a file has more than its record,
so a new rule asks the table. The missions' own scripts (l01-l20) name their armies and stay as they are: they run
with the original's roles.

What it counts (the head of the tool has the whole list): an army, or the army bits of an object's flags, compared
with a number; a literal army given to a variable or to a function of an army; a list of armies written out; an army
used as a truth value; a constant that names an army by a number, with every use; near the word army also a variable
that holds one under another name (`side`, `from`, `to`, `by`, `captor`...), a choice between literal armies, a
`case`; the engine's own tests of the army bits in the bytes a patch expects or writes and in a stub's assembly; in
the scripts `ACT_SET_ARMY` with a number too. It is a count by pattern, made to err on the high side. A line that
names a number for another reason than a role says so in its comment ("not a role: ...") and is not counted - the
shape of a record in the game's own files, the bytes of the engine's test that a patch takes out and answers from
the roles - and every such line is printed apart with its count, so the exemptions stay in sight. `--narrow` gives
the first, narrower count (until 2026-12-18) to compare.
### Who answers a hit

"Answers only whoever attacks it" has one place: `note_hit` in `factions.cpp`, called before each damage of an
explosion. It is the only code that makes a grudge, and `may_target` (Object_FindTarget's army test) only reads it.
Two questions meet there:

- the armies': does the army of the object hit answer the army of the shell at all - the roles' table, the pair's
  stance ANSWERS (`army_stance`; on a map without a table of its own that is the editor's `FACTIONS_PEACEFUL`);
- the object's: can it answer - `can_answer`: it has a weapon, its own or its turret's (the same test by which
  Object_FindTarget gives a shooter no target at all). One that cannot takes no grudge, so no hit makes it a target:
  not a stray shell beside a fight, not a hit aimed at it. It is the same under any table: ANSWERS is a rule of
  armed objects.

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
fields; the world and the unit list are the test's own, `FACTIONS_TEST`) and with `army_roles.cpp`, and checks each pair of armies, armed and
unarmed, hit and not, under each setting, and that nothing else gives a grudge.

### The scripts' questions

`maps\script\armies.lgc` (included by header.lgc, before basefunctions.lgc) declares LocoFix's functions and the
helpers the scripts use:

- `ArmyRole(army, what)` (extern 193): `what` 0 the control (`ARMYCONTROL_NOBODY` 0, `_PLAYER` 1, `_COMPUTER` 2), 1 the
  player's number, 2 the computer's way (`ARMYAI_NONE` 0, `_FULL` 1, `_ORDERS` 2), 3 the `fires` bits, 4 the `attacks`
  bits, 5 the `allies` bits, 6 the `answers` bits, 7 whether it captures, 8 its account's start (-1: the computer's
  endless money, or not set by the roles), 9 its income a minute, 10 the `foes` bits, 11 the `trains` bits, 12 the
  `train_clicks` bits; -1 for another `what` (armies.lgc names them all, `ARMYROLE_CONTROL` ... `_TRAINCLICKS`).
  Any army 0-3; another number is nobody's. `what` 3 is what the guns do: on a map with the editor's `FACTIONS`
  the two sides of the war fire on their own at the neutrals that are not peaceful (bit 2) and do not at the
  pirates that are (no bit 3). The first version of this function (397) answered the original's fixed sets there;
  no script reads `what` 3, and the table's answer is the right one;
- `PlayerArmy(player)` (194): the army of a player's number, -1;
- `SaluteArmy(unit)` (195): the army whose player made the unit salute (below);
- `ArmyIsPlayer(army)`, `ArmyIsFullAI(army)`, `ArmyAddMoney(army, n)`: money only into an army with a player - the
  computer's full AI builds on endless money, the neutrals and the pirates buy nothing;
- `LocalArmy()` (199, restart.cpp): the army of this machine's player - **only for what is shown**. `ArmyIsLocal(army)`
  and `ArmySide(army)` are built on it: an army as that player sees it, 0 its own, 1 an enemy's (the foes), 2
  nobody's, 3 any other. With the original roles that is the army's own number, which is how the game's messages
  are named (`TrainDestroy0` ... `3`); in a match the other player's army is 1. Every message of
  ai_default_event*.lgc asks it, in every game - the two texts they had (`#ifdef PVP` with `PvpSide`, else the
  army's number) are one. `PvpSide` stays as a name for it: maps saved while only a match asked call it;
- `ArmyIsFoe(a, b)`: b is an enemy of a in the goals, the score and the messages (the `foes` bits);
- `ArmiesHpCoeff(nvid, players, computers)`: the difficulty's hit points, one value for every army a player's and
  one for every army the computer's (InitDefault, and a match's PvpInit, which had armies 0, 1 and 3 written out);
- `ArmyStands(army)`, `FoesStand(army)`, `PlayerUnits(army)`: what the mission's end counts (below);
- `ArmyIsNobodys(army)`, `ArmyFires(a, b)`, `ArmyCaptures(army)`; `ArmyVid(nvid, army)` and the counts of a kind
  by role, `PlayerVid(nvid)` (the first player's), `FoesVid(nvid)` (its enemies'), `NobodysVid(nvid)`;
  `NobodysNearest(flags, x, y, r)` and `CaptorNearest(...)`, FindNearestSprite over the armies of that role;
  `ArmyHunts(army, a)`, what a trap of an army takes (the Charybdis: its army's enemies, and a trap that is no
  player's every player's units). The runner the editor writes, wholes.lgc and the game's Captures.lgc
  (`LDepoCapture`, `LMasterCapture`: "neutral" is an army nobody controls, "ours" a player's) ask these.

In menuend.lgc: `ArmyNoDepo(army)` (`IsNoDepo()` is the first player's) and the score's `ScoreLost`, `ScoreKilled`,
`ScoreTaken`, `ScoreNeutral`, `ScoreDestroyed` (below). A language pack that has its own copy of a shared script
(`lang/<code>/game/scripts/*.lgc.patch`: menuend.lgc in en and pl) is read in the place of the game's, so a change to
such a script is made in each copy.

A robot with nothing to do (ai_default_event.lgc `F070_0`) goes back to an infantry car of its army with room for it:
a standing one for any army, a moving one only for the full AI's army, whose train it then stops where it stands to
board (the original's test was army 1, which in a match is the red player: changes.md 465).

The scripts never read role defines of their own: the game's compiler ends a skipped `#ifdef` at the first `#endif`
inside it, so a role is a run-time call.

### The mission's end and the score

**The score** (menuend.lgc) goes by the roles of this machine's player: what it lost (`ScoreLost`), what it
destroyed and took of its enemies' (`ScoreKilled`, `ScoreTaken`: the foes), less what it destroyed of nobody's
(`ScoreNeutral`); the losses' table shows in its middle column everything destroyed that was not nobody's
(`ScoreDestroyed`). The difficulty's two weights are the player's and the enemy's. With the original roles these are
armies 0, 1 and 2 (and 1 + 3 in the column), as the game counted - there the pirates' units still count for nothing,
by the maintainer's word for old maps; on a map with a table every enemy counts as the red army did.

**"The enemy is beaten" and "everything is lost"** are tested by the map's own `main()`, which asks about armies 1
and 0 (the template's text, in every map saved so far; the editor does not write main()), so a map plays them as it
always did. On a map with a table of its own the editor gives those two questions to the roles, in the goals' block
it writes at each save (editor_mission.cpp `goals_block`, always written for such a map: two defines put
`GoalsUnits` and `GoalsToCome` in the place of the template's `NoArmyUnits` and `ArrivalsLeft`):

- "the enemy" is every enemy of the first player's army: beaten when `FoesStand(PlayerArmy(0))` had something
  and has nothing, and none of their trains is still to arrive. What stands of an army (`ArmyStands`) is every
  train car and every building it has - a captured one is its captor's - and the kinds the game itself counts as
  an army (the turrets, a fort's guns); not its mines in the ground, its robots or its crates;
- "the player" is the first player's army: lost when it had units (`PlayerUnits`: the game's list for the player)
  and has none, no factory that can build (`IsNoDepo`, the first player's) and no train to arrive.

The check is the template's, every 5 seconds; `FoesStand` walks the level's units once then.

So an author makes the pirates a proper enemy with one line (`#define ROLE_ARMY3 3` makes the table: the player's
army and the pirates both have a controller, so they fight and are each other's foes) and a save in the editor. The
other conditions the editor writes ask the roles as well (changes.md 406): the car to bring is the first player's,
CAPTURE BUILDINGS counts that player's buildings, DESTROY ALL the kind left to its enemies, an arrival's
condition reads "the player" as the first player's army, "the enemy" as its enemies and "neutral" as an army nobody
controls. A building that can be captured is nobody's and goes to the army of the train that takes it - a player's
always may, the computer's when the map says `ROLE_CAPTURES` (`ArmyCaptures`).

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

The viewing army is `local_army()` (`World.army`, which own_army.cpp sets at every level's start), and whose hidden objects it is
shown is a read of the table: its own army's and its allies' (`ARMY_ALLIES` on a map with a table of its own; no map
without one has allies). The match's
own patches of these tests are gone from mp.cpp. Only the drawing changes: the bars' pictures take their random numbers
from the presentation's generator (draw_random.cpp), so no step of the game differs (changes.md 403).
Some kinds show no bar whatever the army (the money crate, the creatures; a civil robot only under the cursor), and a
mod's type can say when its bars are drawn (`bars`: always, cursor, never - mods.md "When a unit's bars are drawn",
676); `unit_bars.h` holds that decision, the hidden row above it still.

### The player of any army

The original game has one player, of army 0: where the engine means "ours" it tests an object's army bits for zero,
and it gives the mouse to `players[0]`. It also keeps "the army of this machine's player" apart - `World.army`
(+0x21c), by which its messages, the state bar and the mouse tip already go - and never sets it to anything but 0.
`own_army.cpp` makes the rest follow it, in every game (the single one, the editor's test play, a match):

- **At every level's start** (`own_army_level_start`: before the level loads, and at a match's level start)
  `World.army` is the army of this machine's player by the table - in a match the army of its player's number
  (`mp_local_player`), else the level's first player's - and the four players' types (Player +0x08) follow:
  1, the mouse and the keys, for that army alone; 2 for an army played from elsewhere (another machine's player, the
  computer that builds and attacks); 0 for the rest. With the original roles that is 1, 2, 0, 0 as World_Construct
  makes them.
- **Eight of the engine's tests of army 0** ask the player's army instead (one stub each, no test of a number):

  | where | the original | now |
  |---|---|---|
  | Player_CanSelect 0x432364 | the unit is army 0 | the unit takes the player's orders (`unit_commander`) |
  | Player_HandleMouse 0x431503 | the target is army 0 (never rammed) | it takes the local player's orders |
  | Player_CanBuild 0x4323b2 | only army 0 pays | the army pays (`army_pays`: a player's, a computer's with an account) |
  | Player_CanBuild 0x432417 | the queues of army 0's depots count against the limit | of the player's own army's (unit_limit.cpp, before this) |
  | World_ShowsUnitInfo 0x41e8c2 | `players[0]`'s selected unit | `players[World.army]`'s |
  | Train_Update 0x408b2a, Train_Stop 0x40bb41, GameWorld_Run 0x423729 / 0x423a34 | the route of army 0's selected train | of the local player's |

  With the player on army 0 every answer is the engine's own. A match had its own copies of seven of these for its
  two armies and a NOP for the money (mp.cpp); they are gone, and a match does not start unless all eight are in.
- **The click** (factions.cpp) was already the table's: what the local player's click attacks. The engine's second
  test beside it, "a train of army 2 is attacked too" (`cmp eax,0x800` at 0x431a30 and 0x432138), now asks
  `train_clicks` - on a map without a table the trains of an army nobody controls, as before; on a map with one the
  click follows the stance alone, so NEVER stops it on a train as well.
- **One "who is looking"**: `local_army()` and `local_player()` (local_army.h). The four places that had their own
  reading - 0 outside a match, `World.army` in one (army_colours.cpp, interface_texts.cpp, depot_rows.cpp,
  zoom_view.cpp) - ask them; the hover glow is one function (own army, the roles' foe, anyone else), and the bar's
  colour is painted for the local army wherever the game's scripts do not paint it themselves (they paint for the
  first army's player: setarmygamma.lgc, armyside.lgc).

**Whose orders a unit takes** (`unit_commander.cpp`) is a rule of the game, asked by the click and by a match's check
of a command. A unit is its own army's; the one case to decide is a train with cars of several armies, and here two
rules stand side by side. The switch is the table, not the kind of game (`army_train_by_locomotive`):

- the original's roles (a map without a table of its own, outside a match): each car is its own army's, as the
  original has it - the player may select and drive off the enemy's train that took a car of his, and the missions
  were made with it;
- roles somebody chose (the map's author in a table, a match in its players - with one player or several): the whole
  train is its locomotive's army's (changes 329, 332, 333: two players cannot both drive one train).

The engine's three rules of such a train are in the same file and go by the same switch, installed in every game
(`install_train_sides`; a match does not start without them): which candidate a player's guns spare
(Object_FindTarget 0x44a120, `train_spared`), which cars keep their pursuers after a coupling (Engine_HandleContact
0x40acfc, `train_keeps_pursuers`), and whether a car of one's own in a train is enough to couple to it
(Player_HandleMouse 0x431839, `train_couples_own`). With the original's roles each answers what the engine did, for
the player's army in the place of army 0. One thing stays a match's own: stopping the other trains already on their
way to couple to a train another army just coupled (`mp_cancel_links`) - it gives an order as a match's turn does,
and against the computer nobody else is on such a way by a player's click.

A train without a locomotive - its locomotive lost, cars left coupled on the track - is each car's own army's with
the original roles, and where the roles were chosen (a table, a match) the whole of it is its **first car's**
army's (`train_owner_car` in unit_commander.cpp, the one place of the rule: the locomotive, else the first car).
So coupled cars of several armies stay one train with one owner when nothing pulls them: that army's player
selects it, its guns spare it and the other army's fire at its cars that are not their own. Before 2026-12-19
each car was its own army's there (change 334: in a match Ctrl+D ended only one's own cars and a player uncoupled
only a car of their own; now the first car's army has the whole train, as a locomotive's has).

The keys the game's own scripts handle act for this machine's player (dokeys.lgc: `Flagman(LocalArmy())` for the
repair key's script path and the debug keys, which make their units for that army and damage its enemies), and the
scripts' messages are shown from that player's side (`ArmySide`, "The scripts' questions").

**Cost.** `train_spared` is a call for a candidate of Object_FindTarget whose army the shooter fires at, in the place
of the engine's own test and call there (a shooter of the computer's or nobody's returns at once; a candidate that
is no train car after one read). The other two run at a coupling and at a click. Else nothing runs per object per
frame that did not before: the selection test and the click's tests run for the
object under the cursor, once a frame and at a click (a call and two reads of the table); Player_CanBuild's two for
the factory panel's rows; the selection's player and the route's flagman are a few instructions in place of the
engine's own (a load of `World.army` and a compare, no call) at the places the engine already ran them - once a
frame in GameWorld_Run, once per train in Train_Update.

**Players that come and go.** A player keeps its number whoever else is there (`player_army(1)` is the second
player's army also when the first is gone; `first_player_army()` for "the one player"). The match's players are one
list in mp.cpp (`MATCH_ARMIES`), and they do not change while a match runs: a lost machine ends the match for both.
A player leaving a match that goes on would have to become the computer's at one step on every machine - a command
of the turn that changes that list and calls `army_roles_players_changed` - never a call from one machine's
interface. The rule of the trains above is decided when the table is computed, so such a command would also have to
say what becomes of it.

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
repair point a train goes to, the exit of the car to bring, the targets' marks - and the interface follows the local
player's army in every game ("The player of any army"). The shared scripts ask it too (income, messages, keys,
score, hit points, reinforcement, the authors' capture functions, the wholes, a match's end and its kept factory
lists), and so does the runner the editor writes into a map (the arrivals' conditions, capture, the car to bring,
the goals' conditions, hostility for the orders, the copies of the wholes' rules; a map saved before keeps the text
it has, which names the armies and plays the same with the original roles). Still by an army's number, each to be
moved onto the table and none to get a second answer beside it: the computer's AI (trainstact.lgc, ai_events.lgc,
written for army 1 against army 0) and with it what the runner hands to the AI's queue (`arrival_army[i]==1`,
`fight_army`, the editor's `AI_ARMY` in editor_mission.h - one name for it), `NEUTRAL_TRAINS` (the AI window's
knob), the editor's windows (which write no table yet and offer armies by their numbers), the player's side as colours (`PLAYER_SIDE`), choosing an army in a match's lobby, more than
two players. `tools/test_army_numbers.py` follows how many places are left.

**A match is for two.** The table and the rules above take any number of players. In `mp.cpp` the players are one
list, `MATCH_ARMIES` at the file's head (player p plays the army `MATCH_ARMIES[p]`), and what a match keeps per
player goes by a player's number taken from it (`player_of_army`, `local_player`): the pause's rules
(`mp_pause.h`, `players` = the list's length), the order of a turn's commands (by the players' numbers) and the army
each is run for, whose commands are taken at all (`owned`: an army of the list), the factories that share their
build lists, the army `--mp-army` may name, the test modes (the stress test's lists are per army, its random
player `% MATCH_PLAYERS`), and the result: `pvp_tact.lgc` counts the players that still have units, the match is over
when one is left (`pvp_result` = 1 + that player's number, -1 when none is), and a match's kept build lists are one
per army (`depo_last`, ai_default_event_inherit.lgc). No test of an army for 0 or 1 is left there.

What still makes a match one of two, for the step that gives it a lobby (not to be patched one by one):

- the connection: one socket (`g_sock`), one packet a turn from "the other side" (`g_received`), the wait and the
  loss of the connection are that one peer's; the menu's match has one host and one joiner (`LOCOFIX_MP_PEER`).
  `peer_player()` is the one name of "the other machine's player": a turn's commands are "mine and the peer's", and
  the cheat test sends a command in the peer's name;
- the list itself is fixed (0 and 1), not chosen: the armies a match's players take are to come from the lobby and
  from the map's table (the armies it gives a player);
- the pause's texts on screen say "the other player" (`other_asks`, `other_in_menu` are already "any other");
- a player who lost while others play on: `pvp_tact.lgc` ends the match only when one is left, and nothing yet
  shows a lost player their end while the match goes on.