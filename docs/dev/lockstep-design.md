# The network match

Two players, each on their own machine, play one map against each other: the first player (the host) commands
army 0, the second (the joiner) army 1. The match is a deterministic lockstep: each machine runs the whole
simulation, and only the players' commands and a hash of the state go over the network. The rules new code must
keep so that this stays true are in `docs/dev/determinism-rules.md`.

- `src/LocoFix/mp.cpp` - the match: the deterministic mode, commands, turns, the network, the symmetric rules.
- `src/LocoFix/determinism.cpp` - the machinery that makes the simulation deterministic and hashes it.
- `src/LocoFix/lan.cpp`, `src/LocoFix/lan_auth.h` - the menu's HOST GAME / JOIN GAME and the password's proof.
- `game/maps/menu.lgc.patch` - the MULTIPLAYER page; `game/maps/custom_maps/pvp.lst` and the maps switched as match maps - the
  maps a match can be played on (`src/LocoFix/mp_maps.h`, section 2 "The maps").
- `game/maps/script/pvp.lgc`, `pvp_on.lgc`, `pvp_tact.lgc` and the `PVP` parts of the scripts' patches - the match's
  rules in the scripts; `game/maps.new/permafrost` and `game/maps.new/cliffwood` - maps made for it (missions 17 and
  5, formats.md "A map made from a mission").

## 1. Starting a match

The main menu's MULTIPLAYER page asks first for the way, LOCAL NETWORK or INTERNET, then has two pages of its own
for it. Both start the same match: the two games agree on a match key in the menu (section 2), start again, and
prove that key to each other on the match's own connection (section 3). The ways differ in what the key comes from
and where the games meet: on a local network from a password, the joiner connecting to the host's port; through the
internet from a code, both connecting out to a meeting server (a magic-wormhole Mailbox server), then to a relay (a
Transit Relay).

**HOST GAME.** The host chooses:
- a password, 10 to 32 printable characters;
- a port, 7790 unless changed;
- the map, from the list of section 2's "The maps" below;
- the speed, 0.5-2.0 in steps of 0.1;
- each army's money at the start, 0-20000 in steps of 50.

**What the page remembers.** When HOST or JOIN is pressed the menu's script keeps the way (LOCAL NETWORK or INTERNET,
HOST GAME or JOIN GAME), the game server, the map (by its title), the speed and the money in the players' key
(`SetReg`, values `multi_net`, `multi_join`, `multi_server`, `multi_map`, `multi_speed`, `multi_money`; `MultiRemember`),
and LocoFix keeps JOIN GAME's address (`multi_address`, `lan.cpp remember_address`, once the address is a valid one).
The server is kept by its meeting server's address (`LanText(101 + 10 * place)`, the entry's `mailbox`: at most 200
plain ASCII characters), not its place: `OpenLocoland.json`'s `wormholeServers` may be edited, reordered or replaced
by an update. As the page first opens in a run they are read back, each checked against its range, the map looked up
by its title and the server by its address in the lists of the time - LocoFix reads the servers' list whenever it is
asked, not only on the servers' page - and one no longer there gives the first (`MultiRecall`); the way's rows chosen last are the rows chosen. Never the password, the port
or a code.

**The maps** (`lan.cpp read_maps`, the pure rules in `mp_maps.h`, tested by `tools/test_mp_maps.py`). The MAP row
offers the lines of `maps\custom_maps\pvp.lst` (`maps\pvp.lst` up to v0.2.15-beta.4) first (`<map> = <title>` a line, only maps that are there; the built-in maps
and any map without the switch), then every installed map whose own script says it is a match map - the line
`#define PVP_MAP <n>`, n not 0, outside comments, in the first 64 KB of `maps\<folder>\<folder>.lgc` (the map
editor's Mission settings > MULTIPLAYER > MATCH MAP writes it in its settings block, only when on). Those come as the
custom maps page finds and titles them (`custom_maps_found`: never the editor's scratch folders `_new...`, `_run`,
the template, the campaign's `lNN` or a players' campaign's missions, never a folder with `pvp_only.txt`), sorted by
title; a map in both once, `pvp.lst`'s; at most 200. The script is read as bytes, no engine call, no compile. A map
switched off, removed or renamed is gone from the next read: the list is read when HOST GAME's page opens and at
every step of its MAP row (left / right one map, with Shift ten; the row wraps), and the map hosted is the one the
row showed (the page's own copy of the list). A switched map whose path cannot go on the wire or into the menu's
lines - a space (the lines are split at spaces), a letter outside ASCII, over 64 characters - is not offered: the
page's lines name it while nothing else is said there, LocoFix.log too, and the editor says it when MATCH MAP is
switched on and after the map is saved (otherwise its save says "in HOST GAME's list"). Such paths are not
carried: the smaller safe way. A line of `pvp.lst` is refused by the same limits (and for ".." in its path, no such
file, or a path that is no map file - a folder such as `maps\`, offered until 475 as a map titled "MAPS\"); the
page's lines name it with its reason when no switched map is named there, and LocoFix.log lists them all
(`Skipped`, `not_offered_note`).

The joining side looks the host's map up in its own list, read afresh by the same rule (`mp_maps::find`): an entry
whose path is the host's but for the case of its ASCII letters (MyMatch and mymatch are one folder to Windows; the
entry taken is this game's own, and its own spelling is what is opened, hashed and started - the Hello compares the
map's name without case and the file lists in lower case, so such a match starts), and a path with `..`, a drive, a
leading backslash or not of `maps\<folder>\<file>.map` is never taken; the host's text is only compared, cut and
shown. Nothing of a map is ever sent or downloaded: adding a map stays the player's own act (its folder into
`maps\`, or File > Import map). When it is not in the list the page says so, with the map's path and what to do:
"You do not have the game's map ...: get it from the host and put its folder in maps\ (or File > Import map in the
editor)", or, when this game has a map of that path that is not switched, "... it is not a match map here: switch
MATCH MAP on ... or take the host's copy" (told by this game's own maps, never by the disk at the given path). The
files of the map are then compared as before (section 13).

HOST makes the game listen on that port on every IPv4 interface (`INADDR_ANY`, bound with `SO_EXCLUSIVEADDRUSE`).
The page then shows the machine's addresses with the port, one a row, at most three, and a row "+ N OTHER
INTERFACES" when there are more (loopback and link-local addresses are left out); then the map, the speed, the money
and CANCEL. A joiner who fails is noted on the page (for example "A player tried a wrong password: 192.168.1.7") and
the host goes on waiting.

**JOIN GAME.** The joiner types the host's address - an IP or a name, with `:port` when the port is not 7790 - and
the password. When the joining fails, the page says why: a wrong password; the host's computer refused the
connection, or nothing came back (a firewall, an address not reachable - a VPN's address to be used); something
answers that is not a hosted game; another version of the game (both versions named); the joiner does not have the
map; the files a match plays with differ - which, whose copy, what to do (section 13); the host did not prove it
knows the password.

**Through the internet.** Both players choose the same game server from the list - the game's own three
(`wormhole.cpp`, `DEFAULT_SERVERS`) or `OpenLocoland.json`'s `wormholeServers`. HOST GAME asks for the map, speed and
money, then shows a one-use JOIN CODE: the server's nameplate and twelve random signs, for example
`7/K3XM/9TQ4/H7WB`. The joiner types that code into JOIN GAME. A failed meeting spends the code; after three failed
meetings the hosting ends and the host starts again. Neither game listens on a port.

When both sides agree, both games start again into the match (`restart_args`) with the map, the army, the seed,
the speed and the money on the command line and the match key in the new game's environment (section 3). When the
match ends, both start again at the MULTIPLAYER page, which shows how it ended (`--mp-back`).

## 2. The menu's handshake (protocol OL-LAN 6)

A TCP connection to the host's port. Up to WELCOME it carries lines of printable ASCII ending in `\n`, at most 512
bytes each, binary values in lowercase hex; after WELCOME, records encrypted with the keys the handshake agreed
(the same records as the match's, section 3: length, AES-256-GCM, tag), each a line of at most 512 bytes. The host
takes up to 32 connections at once, at most 2 from one address (a third is closed at once), each in a thread of its
own, and limits each: the HELLO must come within 2 s of the accept (5 s from an address that gave the right password
earlier in this hosting; the joiner's game reads its version before it connects and sends HELLO at once), a line
that does not begin `HELLO OL-LAN ` ends the connection at its first wrong byte, and the whole handshake must be done
within 15 s; otherwise the connection is closed. When all 32 places are taken, a newcomer still gets one if some
handshake without the right password comes from an address that connected more often in the last 20-40 s than the
newcomer's: the oldest of that address's is closed for it. A player connects once, a stranger who holds places must
connect again and again (2 s each), so the player gets in and the stranger only waits for a free place. A handshake
that gave the right password is never closed for anyone, nor one in the 8 s after its right HELLO, while its joiner
answers the host's PAKE with its proof (a player who pressed JOIN twice has a count of 2 and would be closed for
strangers of 1). The first joiner to finish its handshake is the match; the others' connections are
closed then. So one who connects again and again, sends slowly, or holds every place from a few addresses keeps no
other player out. A known limit of the experimental version: a stranger who connects from many addresses (some 80 or
more), each no more often than a player (once in 40 s), can still hold every place, and the player then waits for
one to come free. The joiner waits up to 30 s for PAKE, then 15 s
for each line or record.

The two agree on a key from the password with CPace - the same agreement, and the same code (`cpace.h`), as a
match through the internet makes from its code (`wormhole.cpp`): draft-irtf-cfrg-cpace-21, the cipher suite
CPACE-X25519-SHA512 in its symmetric setting (the ordered transcript; no associated data). The session's id (the
draft's sid) is a nonce of each side, 16 random bytes, the joiner's first: the joiner's goes with HELLO, the host's
with its message, so the handshake has no more lines than it had. Each side's message is 32 bytes (an X25519 public
key on the generator the password and the sid give), its 32 random bytes from `BCryptGenRandom`. A meeting through
the internet passes its nonces in a phase of its own (`sid`) before the messages (`pake`), the larger nonce first.

```
J -> H   HELLO OL-LAN 6 <version> <nonce_J, 16 bytes> <version's name>
H -> J   PAKE <nonce_H, 16 bytes> <pake_H, 32 bytes>
           (or ERROR protocol / ERROR version <the host's version's name>, then close)
J -> H   PROOF <pake_J, 32 bytes> <proof_J, 32 bytes>
H -> J   WELCOME <proof_H, 32 bytes>
           (or, after a 1 s pause, ERROR password, then close)
         -- from here on encrypted --
H -> J   SETTINGS <seed> <speed in tenths> <money> <map hash> <map path>
J -> H   FILES <edition> <language> <scripts> <map> <objects> <mods>     (section 13)
           (or ERROR map - the joiner has no such map -, then close)
H -> J   FILES <the host's, the same>
           where a sum differs: J -> H  LIST <n>, n records of its lists; H -> J  the same; both close
J -> H   READY
H -> J   GO
           (or ERROR taken - another joiner was told GO first -, then close)
```

A version's name is OpenLocoland's (`v0.2.15-beta.2`: letters, digits, `.`, `-`, `+`, at most 32), checked
before it is shown; the joiner's page says both ("The host has OpenLocoland v0.2.15, this game v0.2.14"), or,
when the names are the same and the hashes are not, that one of the two copies was changed.

The keys and proofs (`lan_auth.h`; labels are their ASCII bytes without a terminator):

```
K         = CPace(password, CI "OL-LAN-5", sid nonce_J | nonce_H, pake_J, pake_H)[0..32)     the first half of its ISK
proof_J   = HMAC-SHA256(K, "OL-LAN-5 join")
proof_H   = HMAC-SHA256(K, "OL-LAN-5 host")
key_H     = HMAC-SHA256(K, "OL-LAN-5 key host")     AES-256 key of the host's records
key_J     = HMAC-SHA256(K, "OL-LAN-5 key join")     of the joiner's
match key = HMAC-SHA256(K, "OL-LAN-5 match")
```

- The password never goes over the network, and nothing that goes can be used to test a guess of it: one who
  listens learns nothing, and one who takes a side's place (a false host, a false joiner) gets one guess a
  connection - its key is right or it is not - with nothing to try more guesses on afterwards. Protocols 2 and 3
  (PBKDF2 of the password with the host's salt, and proofs over nonces) left that open: the joiner's proof,
  recorded or given to a false host, could be tried against a dictionary at home.
- A message that is not one (not 32 bytes, a point of low order - the shared point comes out all zeros -, the
  side's own message sent back) ends the connection without a word.
- Why CPace (protocol 5) and no longer SPAKE2 (protocol 4): against today's computers the two are alike. SPAKE2
  adds the password to its message as a multiple of a fixed point; one who kept a handshake and can one day
  compute discrete logarithms (a quantum computer) needs two of them - the fixed point's, once for every match
  ever, and one message's - and then tries passwords at home at the cost of a hash each. In CPace the password
  makes the generator, and every password tried costs a discrete logarithm of its own - of this session alone,
  the generator being of its sid too: what was computed against one handshake is of no use against another made
  with the same password. It is not a post-quantum
  agreement: a short or guessable password still falls to one who can afford a logarithm a guess.
- The host compares proof_J in constant time; a wrong one gets `ERROR password` after 1 s and the connection is
  closed. The third wrong password of a hosting ends it (`MAX_WRONG_PASSWORDS`; the page says so and the player
  hosts again), as a hosting through the internet ends after three meetings that failed: one who guesses has three
  tries a hosting, not two a second for as long as the game is hosted. proof_H is sent only after a right proof_J, and the joiner checks it before it reads anything more.
- Only the version and the two CPace messages and proofs go in the clear; the game's settings go encrypted. K is
  of one connection (both sides' random scalars are in it), so a recording of the handshake gives the match key to
  no one, not even to one who learns the password later.
- `<version>` is `lf-<hash of LocoFix.dll>:exe-<hash of Locoland.exe>`. The joiner compares the map hash with its
  own copy of the map (the `.map` and its `.lgc`).
- The host handles up to 32 joiners at once, 2 from one address; the first to send READY is the match and is told
  `GO`; one later gets `ERROR taken` and the page says another player joined first. Only after `GO` does the joiner
  go into the match (protocol 3; protocol 2 had no `GO`, and a slower joiner went into a match whose key the host
  then refused). `GO` is the last word: if the host cancels, or the joiner's connection breaks, in the moment after
  `GO` went, one side starts the match and the other does not, and the one that did ends it after the match's 120 s
  of waiting for the other (section 3) with its message - a known limit of the experimental version (a word back
  after `GO` would close it, at the cost of another protocol number).
- The protocol version fixes the lines and the labels. Protocol 4 was protocol 3 with the key from SPAKE2,
  protocol 5 is protocol 4 with the key from CPace, protocol 6 is protocol 5 with the version's name in HELLO and
  in `ERROR version`, and the files' summary and lists before READY (the labels are protocol 5's: `OL-LAN-5`); a
  game of protocol 2 to 5 that joins gets `ERROR protocol`, and one that hosts answers `ERROR protocol` to a HELLO
  of 6 - the line an older game has always read. Both pages then say the other has another version of the game.

### Through the internet

The games meet through a Mailbox server and then send the match through a Transit Relay (`wormhole.cpp`). The
Mailbox server passes phase messages between the players; the relay passes the encrypted match records. Each game
connects out, and neither server needs a game password or the JOIN CODE. The initial phases are:

```
sid       each side sends a random 16-byte nonce
pake      each side sends its 32-byte CPace message
version   the games prove the key and compare their versions
0         the host sends SETTINGS; the joiner answers READY - or its FILES summary where a sum differs
1         the host sends its FILES summary (beside SETTINGS); the joiner, after its FILES, its lists
2         the host's lists, after the joiner's
```

The phases 1 and 2 hold a line of at most 6200 bytes (`Meeting::MAX_LIST`); a meeting keeps only these phases'
messages, the first of each.

The CPace session id is the two nonces in a deterministic order, so a recorded exchange cannot be reused for a
different meeting. CPace's messages and the nonces are visible to the Mailbox server, but the code is not sent and
the transcript gives the server no offline check for code guesses. The match key is then derived from CPace and
the two games prove it before accepting the relay connection. The relay sees the players' addresses, the token,
and message sizes and timing; it cannot read or change match records without detection. With a plain `tcp://`
relay, someone on the route can steal a token and prevent a match from starting, but cannot read the match.

## 3. The match connection

On a local network the restarted games get `--mp-host <port>` (the host) or `--mp-join <host:port>` (the joiner).
Through the internet they get `--mp-relay-host <relay>` or `--mp-relay-join <relay>`; both connect out to the
Transit Relay. Both ways also pass `--mp-army`, `--mp-seed`, `--mp-speed` and `--mp-money`; the match key (64 hex)
goes in the environment the new game inherits,
`LOCOFIX_MP_KEY`, which it reads and clears at once (the menu's game clears its own copy once the new game has
started). Not on the command line, which the system keeps in its records of started processes and the Task Manager
shows; programs of the same user can read a process's environment as they can its command line, only the key is
there for a moment now (`--mp-key <64 hex>` still gives it by hand or from a tool). The password and K stay in the menu's
process.

On a local network the host listens on the chosen port and the joiner connects, retrying for up to 120 s while the
host's game loads. Through the internet both games connect to the relay using a token derived from the match key;
the relay pairs the two connections and passes bytes between them. Before anything else the two prove the match
key to each other and agree on the keys of the connection (binary). Each side makes an X25519 key pair (RFC 7748,
`x25519.h`) for this connection alone, its private key from
`BCryptGenRandom`:

```
H -> J   "OLM2" | nonce_H2 (16 bytes) | pub_H (32)
J -> H   nonce_J2 (16) | pub_J (32) | HMAC-SHA256(match key, "OL-LAN-2 match join" | T)
H -> J   HMAC-SHA256(match key, "OL-LAN-2 match host" | T)
         T = nonce_H2 | nonce_J2 | pub_H | pub_J
secret   = X25519(own private key, other's pub)            all zeros (a point of small order): no match
key_H    = HMAC-SHA256(match key, "OL-LAN-2 match key host" | secret | T)   AES-256 key of the host's records
key_J    = HMAC-SHA256(match key, "OL-LAN-2 match key join" | secret | T)   of the joiner's
```

The host proves up to 8 connections at once, 2 from one address (more are closed at once): it drops one without a
right proof, or without all of the joiner's answer within 5 s of the accept, and goes on waiting; the first right
proof is the match, and the others still proving are closed. All of it must be done within 120 s of the start, also
while a proof is being read. So one who connects again and again, or sends slowly, keeps the joiner out no longer.
The joiner the menu matched (its address, given to the match as `LOCOFIX_MP_PEER`) is not refused for strangers of
other addresses: when all 8 places are taken, the oldest proof of another address is closed for it. Its own address
keeps the limit of 2 as any other's, and a connection from it closes none of its own address; a stranger behind the
joiner's own address (the same machine or the same NAT) can still hold those 2 places - a known limit of the
experimental version.
The joiner ends the match if the host's proof is wrong. Without `--mp-key` the connection is taken as it comes -
only in the tests, with `LOCOFIX_MP_NOKEY=1`; without that switch such a game ends at once with the reason.
The joiner gives the host's side of the proof 15 s in all, and the handshake's records after it (the echoes of
section 5, the Hellos) must all come within 60 s: a record sent a byte at a time holds neither game longer.

From then on every message - the `Hello`, a turn's packet (section 5), a chat line (section 10) - is one record:

```
length (u16, little-endian, of the message) | AES-256-GCM(key of the direction, message) | tag (16 bytes)
nonce = 4 zero bytes | the record's number in its direction (u64, little-endian, from 0); the length is the
        additional authenticated data
```

AES-GCM is Windows' (CNG, `BCryptEncrypt` / `BCryptDecrypt`). The receiver reads the length (0 or more than 4096
ends the match), the record and its tag, and uses nothing of it before the tag is right; a wrong tag ends the match
("a message of the other player was changed on the way"). A record changed, made up, sent again, left out or put in
another order on the way fails its tag: its number is in the nonce, and the keys are this connection's. Without
`--mp-key` (the tests' `--mp-host` / `--mp-join`) the records go as they are, length and message.

The messages (`Hello` 172 bytes and `HelloMore` 24, `PacketHead` 20, `Command` 60 with its `Arg`s of 8: a tag, three zero bytes, a
u32) go as they lie in memory: little-endian, floats IEEE 754, every gap a field of its own; `static_assert`s in
`mp.cpp` pin the sizes and offsets, so another compiler cannot change the bytes on the wire.

Then both send `Hello` (protocol 11; the host's echoes come before it, section 5): the army, the hashes of
LocoFix.dll, Locoland.exe, `objects.res`, the merged mods (`mods\.merged\`'s files the game reads - only when the
game opened its `objects.res` in place of its own, 0 otherwise: the folder stays on the disk when mods are off -,
and apart the mods' scripts joined for the level), the map file, its script, the scripts the level includes
(section 13), the logic of the script as the game compiled it (below), the pictures (the image file of every
type of the world but the interface's - the ground's, the objects', a mod's -, name and bytes as the game opens
them: a picture carries heights the simulation reads), the language code and the edition (only told, not
compared), the seed, the speed, whether it hosts, and the money. Any difference ends the game; a difference of
files first sends each side the other's lists of the groups that differ (section 13), and the MULTIPLAYER page the
game comes back to names the files; the armies must differ, and one Hello must be the host's and the other the
joiner's - a joiner whose Hello says it hosts (it would set the match's speed and turn delay) ends the match as any
other difference does. The host's speed and money are the match's, and the host's Hello carries the
match's turn delay. Protocol 6 put the script's logic where protocol 5 had the hash of the language pack's script
files, and stopped comparing the language; protocol 9 put both 8s together: the resumed connection and the pictures
(a `Hello` of 172 bytes); protocol 10 compares the scripts the level includes in place of every `maps\script\*.lgc`,
the mods without the developer list's pages and their scripts apart, tells the edition and sends the lists - the
`Hello` keeps protocol 9's 172 bytes, and the mods' scripts and the edition follow in a message of their own
(`HelloMore`, 24 bytes: "HMOR", the mods' scripts, the edition), so that a game of 9 reads a Hello of 10 as one and
says "The two games are not the same: protocol 00000009 vs 0000000a", not "no handshake": games of different
protocols refuse each other (a game of 10: "The other player has another version of
OpenLocoland."). Protocol 11 adds the pause's command (`C_PAUSE`, section 14), which a game of 10 would refuse as
a command that is not one; the Hello is as 10's.

**Languages.** Two games in different languages play together. The language packs' copies of the scripts
(`lang\<code>\maps\script\`, in en and pl; cs, de, hu and ru use the game's own) differ from each other and from the
game's only in texts: comments, the strings of debug lines (`debug_functions.lgc`, the AI's debug prints in
`trainstactfunctions.lgc`) and the end screen's score line (`menuend.lgc`). A string goes only to the screen
(`PrintText`, objects the hash leaves out) and to string variables (not hashed). But a string is in the bytecode
(0x02 and its characters), so each one moves every jump and call after it: the raw code differs. The logic is the
compiled code read into its instructions (engine.md "Bytecode") and hashed without its strings and its statements'
line numbers, with each jump and call as the number of the instruction it goes to (`det_script_logic`,
`determinism.cpp`); every opcode, number, variable slot and extern still counts, so a script that differs in what it
does - one number - refuses the match. Code that cannot be read into instructions is hashed as its bytes, so it
agrees only with the same bytes. The step's hash takes the code the same way (section 9).

What the strings' absence leaves open (checked 2026-12-10). The files' own hashes are still compared as bytes,
strings and all: the game's own scripts the level includes (the language-blind ones and the four files' own
versions; every `maps\script\*.lgc` until protocol 10), the map's script and the mods' scripts. Only the packs' copies are compared through the logic alone, and
there are four: `constants.lgc`, `debug_functions.lgc`, `menuend.lgc` and `trainstactfunctions.lgc`, in `lang\en`
and `lang\pl`. In them a string's text steers nothing before a match's end:
- `constants.lgc` has none in its code (an `#include` path is compiled in, not kept as a string);
- `debug_functions.lgc` and `trainstactfunctions.lgc` only build lines for `PrintText`, `Log` and `PrintDebug`;
- `menuend.lgc` does use texts beyond the screen: file names (`FOpen` of `maps\hiscores`, `win.txt`, `loose.txt`),
  the maps it loads (`Load` of `maps\menu.map`, the outro), registry names for the player's scores and rank
  (`GetReg` / `SetReg` under `SOFTWARE\Gromada\steam\Players`), a string compare (`iff(s1==GetReg(...) && ...)`, the
  score table's own row) and a string's length (`strlen`, a name cut for the table). All of it runs only in the end
  screen (`MENU_STATE_END`), after `Win()` / `Loose()`, which in a match come only with `pvp_result` - when the
  hashes are no longer compared anyway.

So an edited text in one of these copies that would steer logic passes the handshake, but today only the end screen
has such texts. A new pack copy of another script would be compared only through its logic too; one with a text that
steers the match would pass unseen.

**What the protection gives and does not give** (both ways; where they differ, each is named).

Gives:
- The LAN password and the internet JOIN CODE are never sent. CPace gives no offline test for guesses from a
  recorded handshake. A listener, including either internet server, learns nothing to try later.
- A false LAN joiner gets at most three wrong-password attempts per hosting; the third stops hosting. An internet
  code is used for one meeting, and three failed meetings stop hosting. The host proves the key before accepting
  settings, and the match connection accepts only the two games that prove the same key.
- Settings, orders, state hashes and chat are encrypted and authenticated between the two games. The Mailbox
  server and relay are trusted for availability, not for confidentiality or integrity.
- Forward secrecy: the menu agreement uses fresh random values, and every match connection uses fresh X25519
  keys. Later knowledge of the password or code does not decrypt a recording with today's cryptography.
- The match key is passed to the restarted game in `LOCOFIX_MP_KEY`, read and cleared at startup; it is not on the
  command line or in `logs\LocoFix.log`. Another program running as the same user could read the environment while
  the key is present.

Does not give:
- A weak LAN password can still be guessed in three tries. The internet code is random and has 31^12
  possibilities.
- This is not post-quantum protection: a future attacker able to compute discrete logarithms could test a guess
  against a recorded CPace exchange. The twelve-sign code makes that impractical today; a LAN password should
  still be hard to guess.
- Who plays with whom is not hidden. On a LAN, the handshake messages and game version are visible to listeners;
  through the internet, servers see the players' addresses, the nameplate and the sizes and timing of messages.
- A server or network attacker can delay, refuse or end a match. A match can be denied, not read or steered without
  detection. The other player's game is also taken at its word: Hello hashes detect different installations, not a
  deliberately modified game that lies about its hashes.

**While the first connection is made** (`first_connection`: `connect_peer` and the handshake) the game stands in
its level's first step - waiting for the other player at the relay or on the port takes up to 120 s. That work runs
on a thread of its own, and the game's thread takes its window's messages meanwhile, so Windows does not see a game
that stopped answering, and shows the small window of section 12 with "Connecting to the other player..."
(`MpConnecting`) and the way out ("Leave the match": back to the MULTIPLAYER page with "You left the match."). A
failure on the thread ends the match on the game's thread as before.

## 4. The deterministic mode

In a match `mp.cpp` turns on `determinism.cpp`'s fixes, each closing one way in which two machines' simulations
would differ. Some of them every game has (changes.md 202-206): the match does not switch those on again, it runs on
them as a single game does:

| Fix | What it closes |
|---|---|
| a fixed step of 16 ms of game time (times the match's speed); `g_realTime` virtual (starts at 1,000,000, grows by the step); no loading frame driven by the clock | the engine's step taken from the wall clock, and the wall clock read by the simulation and the level's loading |
| the x87 control word `0x007f` - as Direct3D 7 set it in 2003 and every game has it (`fpu_word.cpp`) - held at the level's load and before every step | a drawing layer or a library leaving another word |
| the drawing's and the sound's own random numbers, and those of the interface's objects made through the engine (every game: `draw_random.cpp`) | random draws of the drawing, the sound and the interface |
| interface types (VID class 10 B_TEXT, 19 B_FRAME, VID 603) without a phase random draw, without an object number, outside the hash | texts, messages, route markers and panels made for one player only |
| new blocks of the exe's heap zeroed: `operator new`'s in every game (`logic_side.cpp`, with them `CivRobot +0xb4`), in a match also those of `malloc`'s other callers (`_heap_alloc`) | reads of uninitialised memory |
| `Graphics_UpdateSquall` after the scene, on every step (every game: `logic_side.cpp`) | the wind changed only in drawn frames |
| the object flag 0x8000 (hidden from the local army) outside the hash; the upper flag bits, which start from 0 in every game (`logic_side.cpp`), in it | object state that depends on who is looking |
| faction grudges cleared with their object (`factions.cpp`, from `Object_Destruct`) | a new object inheriting a dead one's grudge at the same address |
| DEP for the process (`SetProcessDEPPolicy`) | data from a packet executed as code |

**Object numbers.** The engine has no stable identifier for an object, and interface objects share its lists. A
wrapper around `GameWorld_CreateObject` gives every simulation object a number of the match's own, in the order the
simulation makes them (interface types left out), and keeps the number <-> object map until the object is
destroyed. Commands and the hash name objects by these numbers.

## 5. Steps, turns and the pace

- **A turn is 4 steps (64 ms).** Commands given in turn T run at the start of turn T + DELAY, at the step boundary
  before the simulation: army 0's commands first, then army 1's, each in the order given.
- **The delay is the match's** (protocol 7). Before the Hellos the host sends 5 echoes (`PING` / `PONG` records,
  each its index) and times them; DELAY is the fewest turns that hold half the median echo (one way) with a margin
  of 30 ms and the echoes' spread, 1 to 8: 1 on a home network, 2 at 60 ms one way, 3 at 100 ms. A game of
  protocol 6 or before sends its Hello where an echo is due: this game says it as the Hellos' check does (`protocol
  00000007 vs 00000006`), not as no handshake (the older one only sees no handshake). The host's Hello
  carries it (`delay`; the joiner's is 0); the joiner takes it, a value outside 1-8 ends the match. Both write it
  to `logs\mp.txt` (`DELAY <n> turns`) before step 0, and it never changes in the match. `LOCOFIX_MP_DELAY=<n>`
  (tests) makes the host send that one whatever the echoes.
- **A turn waits for the other machine's packet of DELAY turns back** (an empty one is sent too): the one with its
  commands for this turn and its hash of that turn's first step, compared then. A network quicker than DELAY turns
  is never waited for; a slower one makes the turns wait. The other machine is at most DELAY turns ahead, so a
  packet for a turn before the one waited for or more than DELAY + 1 turns ahead ends the match. Until protocol 7
  a turn waited for the other machine's packet of the same turn, whatever DELAY: every turn took the network's
  one-way time on top of its 64 ms. A turn whose packet has not come 5 s after it began to wait takes the connection
  as lost and makes it again (section 12); where it cannot be made again - the match is decided, or ten recoveries
  are used up - the wait is 60 s and ends the match. Chat lines in between, or a record sent a byte at a time, do
  not make the wait longer (`turn_deadline`).
- **The simulation's pace is apart from the picture** (`run_steps` in place of `GameWorld_Run`): a wall-clock
  accumulator decides how many 16 ms steps are due in a frame, 1 to 4; only the first pass of the frame draws.
  Before a pass that starts a turn, the other machine's packet is checked without waiting; when it is not there
  yet, the step waits for the next frame.
- **A frame always runs the simulation**, even when it cannot draw (`mp_gate`): a window without focus, GDI mode,
  lost surfaces that do not come back - such a frame skips `BeginScene`, the scene, the minimap and the present.
  `WM_ACTIVATEAPP(FALSE)` does not reach the game, and the window is dragged by LocoFix itself (`mp_wndproc`), so
  Windows' modal move loop never stops the frames; the window's system menu does not open in a match.
- **The frame is 16 ms** whatever the player's `FrameLimit` (`frame_limit.cpp`).
- **The log of the pace.** Every 1024 steps `logs\mp.txt` gets a `PACE` line: the pictures and steps since the last
  one, their wall time, the time this side stood waiting for the other machine's packets (the sum, the turns that
  waited more than 1 ms, the longest) and the pictures whose further steps stood for a packet not yet there. Tests:
  `LOCOFIX_MP_LAG=<ms>` holds every record this side sends that long (a thread sends them in order),
  `LOCOFIX_MP_FRAMEADD=<ms>` makes each picture longer, `LOCOFIX_MP_OLDPACE=1` counts a wait as time owed (as before
  changes.md 229), `LOCOFIX_MP_HOLD=<ms>` stands still once at step 400.
- **The speed is the host's** for the whole match; the speed keys' change is taken back.

## 6. Commands

The player's input still runs through the engine's `Player_HandleInput` / `HandleMouse` / `HandleHotkey` /
`HandlePanelAction` on that player's machine - they read the cursor, the panel, the camera and the minimap. While
they run, the engine functions that change the world are intercepted: instead of running, each call becomes a
command of the local army for a later turn (`enqueue`). The executor calls the same functions on both machines.

| Command | Engine function | From |
|---|---|---|
| `C_ACTION` | `Action` with ACT 9 (salute: selection), 32 (attack), 35 (build), 37 (attack a point), 150 (couple), 151 (ram) - 17 vtable slots of world classes | clicks on the map and the factory panel |
| `C_MOVE` | `Engine_MoveToPoint` 0x4089b0 | a click on the map |
| `C_SETCMD` | `Engine_SetTrainCommand` 0x4078f0 (stop, patrol, mines) | space, patrol, mine laying |
| `C_DETACH` | `Train_Detach` 0x409120 | uncoupling |
| `C_CLEAR` | `Object_ClearCommands` 0x44b020 | before a new order |
| `C_FLAGMAN` | `PlayerBase_SetFlagman` 0x42e060 (the world's part of `Player_SetFlagman`) | selection |
| `C_DEPO_REPLACE`, `C_DEPO_REMOVE`, `C_DEPO_PAUSE`, `C_DEPO_UP`, `C_DEPO_DOWN` | the factory queue's functions | the factory panel |
| `C_FIRE` | `Train_ToggleFire` 0x407d70 | Ctrl+A |
| `C_BEHAVE` | `Unit_ToggleBehave` 0x44cb60 | A |
| `C_REPAIR` | `repair_choice_go` (the key R's `Train_GoToNearestRepair` 0x4088e0, LocoFix's own: the train's army's points first) | R |
| `C_BARSLOT` | `Player_SetBarSlot` 0x430a10 | Ctrl+1..9 |
| `C_KILL`, `C_TRAIN_DEATH` | `Object_OldAction` with act 15 / the train's death, as the script's `Action(Flagman(0), act_death)` | D, Ctrl+D |
| `C_PAUSE` | none: the pause's rules (section 14) | P, the Esc menu opened or closed |

`C_SPEED` exists in the protocol and is always rejected (the speed is fixed).

**Arguments.** An object as its number, a rail point as its index in `g_railMap`, a player as its army, anything
else as it is.

**Every command is checked before it runs** (`owned()`), the same way on both machines; one that fails is skipped on
both (`REJECT` in `logs\mp.txt`, `SKIP` when its object has gone):
- the command's army is the machine it came from (set when the turn is merged, never read from the packet);
- its object is numbered (never a raw address), takes that army's orders (`mp_commander`: a train's car is its
  locomotive's army's, whatever its own - section 7; a train without a locomotive its first car's army's, a factory its own army's;
  except the salute, which input gives to the clicked unit of any side) and has the class the function needs - a train (`spriteClass` 0x15, vtable 0x47536c)
  for train commands, a factory (VID 102, vtable 0x47533c) for factory commands;
- the arguments follow the command's schema: object numbers, rail point indexes in range, queue indexes below the
  queue's length (up from 1, down below length - 1), a vehicle from the factory's build list, coordinates finite and
  on the map within 2000, a train command only 0, 0x18 or 0x19 with no target object, a bar slot 0-9, the exact
  number of arguments; `Action` only with the six ACTs above, 150 and 151 only on a train;
- an attack's target (ACT 32) and a salute's unit (ACT 9) are Units (`is_unit`: the C++ classes built on `Unit`, ctor
  0x44c0a0 - Engine, Depo, Building, Creature, CivRobot, Avia, class 7), never a shell, an effect, a rail or a region,
  whose smaller heap block the act's code would read at a Unit's offsets; the target is, as the input gives it
  (`Player_HandleMouse` 0x431a1c), a Unit of the other army or a neutral train;
- selection only of one's own train or factory.

**Orders the engine takes but the input never gives** are left out as well. The input's own rules are in
`Player_HandleMouse`, `Player_HandleInput` and the factory panel, not in the functions the commands call, so
`owned()` repeats them - from the world alone, never from a player's panel or cursor, which only that player's
machine has:

| Order | The input's rule | Without it |
|---|---|---|
| couple (ACT 150) | another train that has a car of one's own army (`Train_HasArmy`) and no other army's car with power (`unit_commander.cpp` `train_couples_own`, the rule of a level whose roles somebody chose, changes.md 329), or no working locomotive (`Train_IsUnpowered`, called at 0x43187d only) | `Engine_CanCoupleWith` (0x40ab30) couples whatever has the link command: the other player's train, locomotive and all, could be coupled and towed to a repair point |
| ram (ACT 151) | another train, not one that takes one's own orders (0x431503, by the locomotive's army), by a train that can drive (`TrainStats` power not below mass) or the airship's cart (VID 35) | one's own trains rammed |
| attack (ACT 32), attack of a point (ACT 37) | given to the selected train | a fort's guns, a mine or a robot ordered where to fire |
| attack's target | a sprite type over 2, not hidden from the other armies by its type (flag 0x20000 `P_InvisibleForEnemy`: a mine), not what the cursor captures instead (`Object_HasTowerNearby` 0x432240: a fort or mining plant with no tower) | the other player's mines shot without being seen |
| salute (ACT 9) | one's own or army 3's unit, a neutral that is no train, of the other player only the golem (VID 409; 0x43211d); in a match also never a unit in its death animation | `Object_Action` sets the salute's animation at once, on the other player's units too |
| build (ACT 35), queue replace | the unit limits `Player_CanBuild` greys the panel by (the army's units of the type and those queued in its factories against `maxUnitArmy`, all armies' against `maxUnit`); for a replace the money for the price's difference (`Player_CanAfford`) | `Depo_AddToQueue` knows no limit, and `Depo_ReplaceInQueue` (0x404fd0) takes the new price without a look at the money: a cheap entry replaced by a dear one left the money below 0 |

`Player_CanBuild` itself is not called: it reads the panel's picked entry (`Player_CanAfford`) and counts army 0's
queues for every army.

**A packet** is accepted only for a turn the other machine can be at (the current one up to current + 4) and only
once, with at most 64 commands; anything else ends the match. Local input beyond 64 commands in a turn waits for
the next one. Strings of `Hello` are cut at the end of their fields.

## 7. Two players in the engine

On each machine `World.army` is the local army; the local player is a human (type 1) and the other a computer
(type 2), whose input functions do not read the local mouse. Where the engine took "the player" to be army 0, a
match uses the local army in the interface and the object's own army in the rules:

- **The interface** is not the match's own any more (changes.md 405): `own_army.cpp` sets `World.army` and the
  players' types from the roles at every level's start and answers the engine's tests of army 0 by the player's army
  in every game - `Player_CanSelect` (one's own trains and factories), `Player_HandleMouse`'s own target,
  `Player_CanBuild`'s money (the armies that pay), the selected unit's highlight and the route
  (armies.md "The player of any army"). The match says which player's number sits at this machine
  (`mp_local_player`) and which army each player has (`mp_player_army`), and does not start unless all eight tests
  are in. The units' numbers and activity points and the enemy's hidden mines go by the viewing army
  (`local_army()`) in every game since changes.md 403 (`unit_info.cpp`, armies.md "What a player sees").
- **Targets:** who fires at whom on its own is the roles' table in every game (`factions.cpp`'s `may_target`,
  armies.md): in a match no army is the computer's that builds and attacks, so nobody targets neutral trains on
  its own whatever `SetEnemyCanAttackNeutralTrains` says; an order to attack a neutral train still works (a
  command's target is checked by the same table as the click: `army_attacks`, `army_attacks_trains`). A match
  does not start on the engine's own army test (`factions_army_test`). A shooter of a player's army spares a car of a
  train that takes its own army's orders (the cars
  its side's locomotive tows) and a car of the train it stands on, nothing else (`unit_commander.cpp`
  `train_spared` in place of 0x44a120 ... 0x44a13d, in every game; the original's roles keep the engine's rule
  there). The engine's rule for army 0 - every train with a car of one's own in it - made
  a train that towed one car of the other player safe from all that player's fire that is not ordered, the forts'
  too (changes.md 333). The four enemy tests are `factions.cpp`'s `enemy_test` in every game: what the local
  player's click attacks in the roles' table - in a match the other player's army.
- **Coupling another army's car:** orders against the coupled cars are cancelled for the cars whose army differs
  from the coupling train's (`unit_commander.cpp` `train_keeps_pursuers` in place of 0x40acfc, in every game); in
  the engine, and with the original's roles, only cars not of the player's army.
- **Orders to couple to a train another army coupled:** right after a coupling that leaves the train with a
  locomotive, every train of another army than the coupling train's on its way to couple to it (`COM_ENGINE_LINK`,
  the goal in the new train) is stopped (`mp_cancel_links`, called by `mp_coupled` in place of the call at
  0x40acd0): the order was allowed for cars standing alone, and the engine asks nothing more at the contact, so
  two players ordered to the same cars made one train of both (changes.md 329). An order given afterwards is
  left out by the rule of section 6 (`train_couples_own`: no other army's car with power in the train).
- **Whose train it is:** a train takes the orders of its locomotive's army (`unit_commander.cpp`, the rule of a
  level whose roles somebody chose, a match's players among them - armies.md "The player of any army";
  `Engine_FindLocomotive` 0x407fa0), not of each car's own: `Player_CanSelect`, the input's own train to ram and
  every train command's check go by it. The player whose locomotive tows another army's cars selects them, orders
  through them and may destroy them; the player they came from cannot select them, and commands on them are left
  out (the car's own army let that player drive the train off or end it with Ctrl+D, changes.md 332). A selected
  train that went to the other army is no longer selected, from that step, on both machines (`drop_lost_flagmen`).
  A train without a locomotive is its first car's army's (unit_commander.cpp `train_owner_car`; since 2026-12-19,
  changes.md 406): it can hold both players' cars, and the whole of it takes that army's orders, as a
  locomotive's train does. Before, each car was its own army's there (changes.md 334).
- **Orders to ram a train one's own army coupled:** the same moment as the orders to couple above, the coupling
  army's other trains on their way to ram a car of the coupled train (`COM_ENGINE_CLASH`) are stopped.
- **Repair:** R sends a train to its own army's repair point nearest by the route (then a neutral one, then a
  ruin), the same rule as outside a match (engine.md "The repair point a train goes to"): a command of its army,
  queued in the input phase and run at the turn's step (`C_REPAIR`, `repair_choice_go`).
  The hook is `repair_choice.cpp`'s, installed before the match's; a match does not start without it
  (`mp_hook_missing`, as for the hooks of the list): the original would run on the pressing machine alone. Test:
  `LOCOFIX_TEST_NO_REPAIR_HOOK=1` leaves it out.
- **The factory build lists** are shared by both armies.

## 8. The match in the scripts

In a match LocoFix opens `maps\script\pvp.lgc` as `pvp_on.lgc` (`#define PVP 1`, `options.cpp`). `header.lgc`
includes `pvp.lgc` after `constants.lgc` (a language pack replaces `constants.lgc`) and `pvp_tact.lgc`. Under `PVP`:

- **No AI for army 1:** no `TrainsTact`, no AI part in `DepoFree` and no `SetMoney(1, 999999)`; `TrainCreated`,
  `UnitCreated`, `DepoDestroy`, `UnitDestroy`, `EnemyLinked` and `TrainClash` keep only their shared part
  (`ai_events.lgc`).
- **Symmetric rules** (`pvp_tact.lgc`): both armies get the same money (`MatchMoney()`, extern 198: the host's
  `--mp-money`, or the map's `PVP_MONEY` when none) and the same HP multipliers (the difficulty does not apply).
- **The money by the army that earned it** (armies.md "Money"): both armies are players (`army_roles.cpp`), so a
  mine's income, a creature's coin (the army whose salute command it was, noted as mp.cpp runs it), the crate, the
  map's money and its unit limits go to each player's army alike - before, a mine and a creature paid only army 0.
- **The result** (`pvp_result`: 0 the match goes on, 1 army 0 won, 2 army 1 won, 3 a draw) is computed in the
  shared script for both armies in the same check (every 5 s of game time): an army without units and factories
  has lost, both at once is a draw. On a result both
  machines `SetAutoReBirth(0)` and `Pause(1)`, and each shows its own end screen by `LocalArmy()` (extern 199,
  the local army). After a result the hashes are no longer compared from the turn that saw it on (`OVER` in
  `logs\mp.txt`); the DELAY turns before it, played before the end but compared only at that turn or later, still
  are, so a desync just before the end is still found.
- **The logic runs every step**: the map's logic is not behind the Esc menu's gate. One player's Esc menu does not
  pause the game (`menutact.lgc`); both players' menus open, or a pause both asked for, hold the match for both
  (section 14). While this machine's menu is open the local player's input to the map is skipped (`HandleInput_mp`), and
  Tab moves past RESTART MISSION, which is off. Nor does it touch what the logic reads back: under `PVP` it leaves
  the map's light alone (the single game darkens it with `SetGamma` while the menu is open; `daynight.lgc` reads the
  light with `GetGamma` when the rain or the night comes and turns the lamps 157 / 158 by it, so one machine's menu
  changed its world alone, up to minutes later; the map is not darkened under a match's menu) and never
  calls `Pause(0)` (the match is paused only for both, and one machine's `Pause(0)` let its game alone run on). Its objects are interface (B_Frame, B_Text: outside the hash,
  no random draw), its functions' local variables are not in the script's symbols, and its only `iff` - MenuTact's
  first read of the volumes - runs at the first step on both.
- **Messages are relative to the side**: event messages (`ai_default_event*.lgc`) use `PvpSide(army)` (0 one's own,
  1 the other's), and "mine placed" goes only to the one who placed it.
- **A destroyed factory comes back with its build list for both armies**: a factory's ruin (VID 103) turns back
  into the factory after its 120 s (the ruin's `lifeTime`), a new object with no build list. `dDepoDestroy` keeps
  the destroyed factory's list and orders (`GetCommands`) and `dDepoBirth` gives them to the one that comes back
  (`SetCommands`) - in the single game for army 0 and the neutrals in one `depo_com`, the last destroyed one's.
  Under `PVP` every factory keeps its own, by its place (`depo_keep[]`, `DepoKeepSlot`: the ruin and the factory it
  turns back into stand where it stood; the nearest kept place within 64 px): two factories of one army, a
  captured one, a neutral one, the pirates' each come back with theirs, and one destroyed twice with the list it
  had then. A factory with nothing kept at its place (made by a script) gets its army's last one (`depo_com`, army
  1's `depo_com1`). The lists of armies 0 and 1 are the ones `share_build_lists` gave at step 0, which nothing else
  would give again. What comes back is the list and the orders, never the queue: a dying factory has paid its queue
  back (changes.md 336), and the new one starts with an empty queue and no entry being built, so a restored build
  order releases nothing. The army's unit limits (`AddUnitLimit`) are the army's, not the factory's; a map rule that
  adds a unit to a factory's list at a time (the editor's `unlock_*[]`) finds no factory while it is a ruin, and the
  unit is not added - as in the single game.
- **No cheat keys** (`dokeys.lgc`).
- The script variables of this machine's own - the music, the Esc menu, the end screen, the registry's player
  (`LOCOFIX_DET_SVSKIP` in `mp.cpp`) - are outside the hash; the bytecode is hashed too, because `iff` turns into a
  jump after it first holds. `tools/test_script_view_vars.py` keeps the list whole (determinism-rules.md rule 15).

## 9. The hash and a desync

Every step the world's hash is computed (`logs\mp_det.txt`): every simulation object of the 16 layer lists in their
order (by number: VID, flags, position, speed, HP, animation, direction, frame, timer, commands, and its target and
links as numbers), the order of the spatial grid and of the unit list, the four players' money, the wind (its
direction and strength, the squall's bit and its two globals - not the rain's and snow's starting and stopping
bits, which the drawing moves), the script's variables and bytecode, and the simulation generator's state. The bytecode counts as its logic (section 3,
"Languages") and what the running script changed in it since the level began - an `iff` writes a jump over its
statement's first instruction, the mods' guard turns a call into a push - each change as the instruction it changed,
its new opcode and, for a jump or a call, the instruction it now goes to: two games in different languages agree.
Each turn's packet carries the hash of that turn's
first step; the other machine compares it with its own. A difference is written as `DESYNC` in `logs\mp.txt`, and at
the first one both machines write the full state of the next step to `logs\mp_det.txt`, so the two files point to
the first object that differs. There is no recovery: the engine cannot save its whole state.

In a match of the menu (`--mp-key`) a desync ends the match on both machines: each sees it at the same turn, and once
the next step is in `mp_det.txt` each writes a report to the desktop, `OpenLocoland-desync-host-<date>.zip` or
`OpenLocoland-desync-join-<date>.zip` (`report.cpp`: the files of the launcher's problem report - summary, LocoFix.log,
error logs, edition, mods - with `mp.txt` and `mp_det.txt`; the user's folder written `<user>`, the IPv4 addresses
of the network lines and a host given by its name `<address>`, the match key `<key>`; the players' chat is not in
`mp.txt` at all, section 10). Then the game does what the launcher's "Report a problem" does: a
message box says the match ended because the two games stopped agreeing (`MpDesync`), names the zip and asks
whether to open GitHub's page for a new issue (`report_question`); the page's text is filled in with "Multiplayer
desync", the side (host or join), the map, the turn and step of the first desync, the two hashes, the problem
report's facts and a request to attach both players' zips to that one issue - the player attaches the zip, nothing
is sent by itself. Explorer opens with the zip selected and the game ends (no way back to the menu). The tests' matches (`--mp-host` / `--mp-join` without a key) only log a desync, as before;
`LOCOFIX_MP_STRICT=1` ends any match at once. `LOCOFIX_MP_EVILTEST=6[,<step>]` (tests) adds 1 to this side's money at
step 200 (or the one given): a desync.

## 10. The chat

Tab opens a line at the bottom of the screen (not while the Esc menu is open); while it is open every key goes to
the line - printable characters, Backspace, Ctrl+V; Enter sends it, Esc or Tab closes it, and nothing reaches the
game. A line has at most 100 printable ASCII characters and travels in its own packets between the turns'
(`CHAT_MAGIC`); the last 6 lines are shown for 15 s, and at most 3 of the other player's lines a second (a flood is
read and dropped). System lines (the game's own, such as the hint at the start, in the pack's language) are drawn
in another colour. The chat is drawn at the interface's size (as the pause and the keys' card), its lowest box above
the state bar, and a line too wide for the picture is wrapped at its spaces onto more rows. The chat does not touch
the simulation.

"Nothing reaches the game" takes two messages per key: the game's loop translates its messages (`TranslateMessage`),
so a key press has a `WM_CHAR` behind it, and the game reads most of its hotkeys from that one (`Player_HandleHotkey`
0x430c70: space stops the train, A, R, the digits; `GetKey` of the scripts). The chat takes the `WM_KEYDOWN` and the
characters of a key it took, the key that closes the line included. Until 2026-12-12 it took only the `WM_KEYDOWN`:
what a player wrote gave the selected train orders, and on the end screen the Enter that sent a line (or a space in
it) pressed CONTINUE (`menuend.lgc`: space, Enter and Esc go on), which ended the match's connection for both.

No log has what the players wrote: `logs\mp.txt` gets `CHAT mine` or `CHAT theirs` for a line - that a side wrote
one, not its text and not its length (the logs are sent around: a report's zip, a tester's). The game's own lines
(`CHAT system ...`) stay as text.

The chat works on the end screen too: the match's turns go on behind it (section 11) and carry the lines until one
player leaves; Tab opens the line there, since the end screen has its own state (`MENU_STATE_END`), not the Esc
menu's. The end screen itself goes on only by a click on CONTINUE in a network match: its keys (space, Enter, Esc)
are left out (`mp_wndproc`, their `WM_CHAR` once the match is over), because going on ends the connection for both
and an Enter pressed without the line open - by a player about to write - did that. `LOCOFIX_MP_KEYLOG=1` (tests) writes every key press and character that reaches the game to `logs\mp.txt`
(`KEY down <vk>`, `KEY char <code>`).

The keys' card (`controls_card.cpp`) shows at the top centre for 12 s once the other machine is connected, the same
moment as the hint, and for 8 s on F1 (hidden again by F1; not while a factory's build list is open, where F1 builds);
an F1 while the line is open is left to the line, as the chat takes the keys first. It is a view only, as the chat is.

## 11. The end of a match

A match ends with a result (section 8), when the other player leaves (it says so: `BYE`, section 12), when a lost
connection does not come back (section 12), when a packet breaks the rules (section 6) or when the handshake
disagrees. A match started from the menu then starts the game again at
the MULTIPLAYER page with how it ended: "You won the match.", "You lost the match.", "The match ended in a draw.",
"You left the match.", "The other player left the match.", "The connection to the other player was lost.",
"The other player has another version of OpenLocoland." (translated by the language pack, `Lan*` keys in
`[Editor]`), the words of the files that differ (section 13), or the reason in English. A match started by hand ends with a message box.

## 12. A connection lost in the middle of a match

A connection that breaks does not end the match while both games still run. Each stands at a turn's edge, waiting
for the other's packet (section 5): the two simulations hold the same match, at most DELAY turns apart, and nothing
of the state has to travel. So both make the connection again and the match goes on from the turn it stood at. A game
that was closed or crashed cannot come back - the engine cannot save its state (section 9).

**Lost, or left.** The connection is lost when a send or a receive fails (closed, reset) or when a turn's packet is
5 s overdue (`LOST_MS`: a packet goes every 64 ms, so that long means a cable, a network that changed, a machine
asleep). A game that leaves on purpose - the Esc menu's way out, its window closed, the end screen left, any end
`fail()` gives - first sends `BYE` (a `PacketHead` with `BYE_MAGIC`), and the other ends at once with "The other
player left the match." A game that was killed sends none: the other tries to connect again until its tries are
used up. A wrong guess (the other machine only stood for 5 s) costs a connection made again, not the match. Not
made again: a connection lost once the match is decided (`pvp_result`: each game shows its own end), and one after
ten recoveries of one match (`MAX_RECOVERIES`) - those end the match as before.

**The next connection's key.** At every connection's proof - the first and each one made again - both sides compute

```
next key = HMAC-SHA256(this connection's key, "OL-LAN-2 match recovery" | X25519 secret | T)
```

and it takes that connection's key's place in memory (the match key itself is gone with the first connection, as
before). A connection made again goes the same way as the first, with the key the connection before left: its
token at the relay (`HMAC(key, "OL-LAN-2 relay token")`), the two proofs, and the records' keys from a new X25519
pair (records count from 0 again under new keys). So every connection has a token of its own: nobody who saw one
on its way to the relay (in the clear, with a `tcp://` relay) knows the next before it is used, and an old one
brings nobody to the relay in the other game's place.

The two sides do not take the next key at the same moment: the host when it sends its proof, the joiner when it has
checked it. A connection that breaks between the two leaves the joiner with the key before. The host therefore
keeps that one until the joiner's first record of the connection shows it has the new one, and until then takes a
proof made with either. At the relay, where the token is the key's, such a host waits 20 s under one key's token
and then under the other's, by turns, until the joiner is there (the joiner waits under its one token until the
recovery's end); these changes of token are not counted as tries (`mp.txt`: "the other key's token next, not
counted"). The Transit Relay takes a token again - it only keeps who waits now (its `server_state.py`;
tried 2026-12-12 on transit.magic-wormhole.io and relay.mw.leastauthority.com: a token works after a lonely wait
that was dropped, and after a pair that ended). A game's `side` at the relay is one for the process, so the relay
never glues a game to its own connection that broke unseen and still waits there; the other game may be glued to
such a one - its proof then fails within 5 s, both come again, and the dead connection is used up.

**The tries.** The first try comes at once, the next after 2, 4, 8, 16, 32 and 64 s (`RETRY_WAITS_S`: a public relay
limits how often one may come); the try after the 64 s is the last. Only a try that reached the other end and failed
there counts and makes the wait longer: the relay or the host refused, closed, or glued the game to a stranger whose
proof failed. A try that did not get out - the name not found, nothing answered the connection: no network on this
side - is not counted, and the next comes after the last wait again (2 s when no try has counted yet). So that
this loop stays quick, one try's connection gets 3 s (`AGAIN_CONNECT_MS`; the system's own wait is about 20 s), and
a relay's name is looked up on a thread of its own with the same 3 s (`getaddrinfo` takes no time limit and stands
about 20 s without a network): `tcp_connect` keeps the address of a connection that worked and connects to it at
once, with the lookup beside it. The lookup also says whether a refusal is the relay's: a NAT that lost its network
answers a connection with a reset of its own (seen with VMware's NAT), which alone would count as a try that got
out; a refusal with the name not found is a try that did not get out. A try that reached the relay, or the
host's listening, waits there for the other game; all of it ends 180 s after the recovery began (`RECOVER_MS`).
In a LAN match the host listens on its port again and the joiner connects to the same address.

**Where the match stands.** The first record each way of a connection made again is `RESUME`: `need`, the first
turn of the other's packets this game has not got, and `next`, the turn after the last it sent. Each then sends the
other's missing packets again, as they went (the last 64 turns' are kept, `g_sent`; the other can be 2 * DELAY + 2
turns back at most), and the turn that waited goes on. A `need` or `next` that cannot be (beyond what was sent or
kept) ends the match. Chat lines on their way when the connection broke are not sent again.

**On the screen.** The game's thread stands in the step that needs the packet, as it does for a late one, and the
picture with it; the connection is made on a thread of its own. A small window over the game's says "The connection
to the other player was lost.", the try under way or the seconds to the next (`MpLost`, `MpLostTry`, `MpLostWait`),
and has a button to leave the match (`MpLostLeave`); the game's keys and clicks are dropped meanwhile. In exclusive
full screen the window may not show; the match waits all the same. A connection lost while the match is paused
(section 14) is made again the same way; the pause goes on after it.

**The log.** `logs\mp.txt`: `LOST step <n>: <why>`, a `RECOVER try <n> at <ms>: <why> - the next in <s> s` for each
failed try ("did not get out, not counted" when so), `RESUME mine need .. next .., theirs ..: <n> packets sent again`
and `RESUMED step <n> after <ms>`. Tests: `LOCOFIX_MP_DROPTEST=<step>` closes the connection on this side at that
step (`<step>+<step>` at each of them); `<step>,1` sends a `BYE` there instead; `LOCOFIX_MP_DROPPROOF=1` makes the
joiner break its next connection made again once, after its proof and before the host's.

## 13. Which files differ

Two games refused each other only with hashes ("maps\script 452ac69d vs 3d849af2, the script's logic ...", the
Discord report "Unable to connect", 2026-12-16), after both had started into the match and come back - twice - and
nobody could tell from it which file, whose, or why: it was two clean copies, one built from the Russian Steam depot
(changes.md 354). Since changes.md 355 the games compare the files a match reads before the match where they can,
name the files that differ, say whose copy changed them and what to do, and keep it for a problem report.

**What is compared.** One table for what a match reads and what it does not (`mp_files.cpp`'s groups; "menu":
`lan.cpp`'s FILES before READY; "Hello": `mp.cpp make_hello`):

| What | Before (OL-LAN 5, Hello 9) | Now (OL-LAN 6, Hello 10) | Can it part the simulation |
|---|---|---|---|
| LocoFix.dll, Locoland.exe | menu (HELLO's version), Hello | the same; the versions' names told | yes: the code |
| `objects.res` | Hello | menu and Hello (`objects`) | yes: the types |
| the merged mods' files (`mods\.merged\`: `objects.res`, `numbers.tsv`, the icon atlases) | Hello, with every file of the folder | menu and Hello (`mods`), without `shiftb_mods<n>.txt` | yes: the types and their numbers |
| `shiftb_mods<n>.txt` (the developer list's pages of the mods) | Hello (in the mods' sum) | not compared | no: a text page, written in the player's language when first opened (`mods.cpp`) - two games of the same mods parted by it |
| the mods' scripts joined for the level (`mods\.merged\scripts\`) | Hello (in the mods' sum) | Hello alone (`mods_scripts`): written at the level's load | yes |
| the mods in use, one by one | - | named only (`modlist`: each mod's folder and the hash of its files) | through the merged files |
| mods not in use (off, the launcher's box) | - | - | no: not read |
| the map, its script | menu (SETTINGS' map hash), Hello | the same, and their lists (`map`) | yes |
| the map's ground picture (`<map>.vid`) | Hello (the pictures) | menu (`map`) and Hello | yes: heights |
| the map's `.band`, `.lakes` | - | - | no: the editor's alone, the game reads neither (formats.md "Map files") |
| the mission's texts (`brief.txt`, `objectives.txt`, `win.txt` ...) | - | - | no: shown only |
| the scripts the level includes | Hello: every `maps\script\*.lgc`, nothing outside `maps\script` | menu and Hello (`scripts`): the map's script's includes, followed through (`script_closure`) | yes |
| a script of `maps\script` no level includes | Hello | not compared | no: the compiler never reads it |
| a script outside `maps\script` the map's script includes | - (the logic only) | compared | yes |
| the language pack's copies of the scripts | the logic only | the logic only; listed when the logic differs, to tell whose pack is changed | yes, through the logic |
| the script's logic | Hello | Hello alone: known when the level is compiled | yes |
| the pictures of the world's types | Hello | Hello alone: the level's types | yes |
| music, sounds, fonts, `strings.ini`, menus' texts | - | - | no: view |
| the launcher's Cheats, All missions | - | - | no: a match's scripts get the "off" files whatever they say (`options.cpp`) |
| the registry's `Mods` | through the mods' sum | the same | yes, compared |
| the registry's `Cores`, `MergedShadows`, `MinimapSize`, `InterfaceScale`, the screen | - | - | no: the editor's and the drawing's threads, the view |
| `OpenLocoland.json` | - | - | no: only the internet's servers (`wormholeServers`) |
| the seed, the money, the speed | Hello | the same (the host's) | yes |

The set of scripts is made from the files themselves, so the menu makes the same one before the level as the match's
Hello: the map's `.lgc`, then every `#include "<path>"` in it and in the files it names - the game folder's file
and the language pack's copy -, and beside a name the files LocoFix may open in its place (`<name>_on.lgc`: `pvp`
in a match, a whole's kind, the Cheats and All missions ones too; `<name>_beside.lgc`: the citadel beside the
authors' own, `wholes.cpp`). Comments and `#ifdef` blocks are not told apart:
the set is never smaller than what the compiler reads, only larger - more compared, never less. A path out of the
game folder is compared by its name alone. Nothing that reaches the simulation is compared less than before: the
script's logic still covers all the compiled code. Doubtful, and kept strict: the scripts' bytes (comments and
texts the logic leaves out), every `#ifdef` branch, the mods' icon atlases (the interface's pictures).

**Each file's state.** `build.py` (and so Setup) writes `logs\installed.tsv`: every file it put in that a match
compares - `objects.res`, the scripts (the language packs' copies too), the maps and the pictures - with its size
and the first 16 hex digits of its SHA-256. A file's state is "as installed" (`i`), "changed since" (`c`), "not one
of the install's" (`x`), or `?` without the list (a game built before it). A mod is always `x`: the player's.

**Before the match** (`lan.cpp`, section 2): after SETTINGS the joiner sends its FILES summary - its edition and
language (told, for the log), then the summed hashes of the scripts, the map, `objects.res` and the mods -, the
host its own. Where a sum differs, each sends the lists of those groups (the mods one by one beside the mods'
files): on a local network `LIST <n>` and n records of at most 496 bytes (at most 160), through the internet one
message of at most 6000 bytes in the meeting's phase 1 (the joiner's) and 2 (the host's). Both name the files: the
joiner's page says it and the joining ends, the host's page notes it and the hosting goes on (through the internet
the code is spent: a new one). The match's Hello stays the last check: the pictures and the script's logic can only
be known there.

**At the match** (`mp.cpp files_differ`): Hellos of the same game whose files differ make both send the lists of
the groups that differ - a record `MPFL` with the count of parts (at most 64), then each part, `MPFP` and at most
3500 bytes of text, 40000 in all (both send before they read: the connection holds that much) - and both read the
other's. The pictures' list is the world's types' image files; the script's logic lists the language pack's
copies. The game then starts again at the MULTIPLAYER page with "The two games are not the same." on its command
line and the page's words in `logs\mp-last-refusal.txt` (the command line takes ASCII only; the words are in the
pack's language). Two games of different protocols, or of another LocoFix.dll or Locoland.exe, say "The other
player has another version of OpenLocoland." without lists. A list that does not come in time ends the match on
the handshake's wait, as before.

**The lists on the wire** (`mp_files.h`): printable ASCII, tokens apart by a space; `G:<group>:<n>:<total>` and n
entries `<name>:<size>:<hash>:<state>` - the name lower case, `%XX` for `%`, `:`, the space and every byte outside
0x21-0x7e, at most 120 bytes (a longer one is sent cut: both sides cut alike); the size in decimal, the FNV-1a 32 in
8 hex digits, the state one of `i c x ?`. A sender out of room sends a part, the header says how much: the other
side then names no file "only here" that may be among the ones not sent. The other side's text is untrusted
(`parse`): nothing of it is taken unless all of it is one - a known group once, at most 1024 entries a group and 2048
in all, 200000 bytes, every field of its kind and length, no name twice in a group, no control byte in a name. Its
names are only compared, shown and logged, never opened, never a path of this machine.

**The words** (`mp_files.h words_for`, the pack's `Mp*` keys in `[Editor]`): what differs, whose and the first
three names ("The other player's game has changed scripts: maps\script\train.lgc and 2 more."), the likely cause,
what to do. Whose: a side's file changed since the install or not one of it makes that side's copy changed; a file
of the install one side has and the other lacks, the other's (it lost it); both as installed and still different -
two clean copies of one version that differ, the game's fault - says so and asks for a problem report, never
blaming the player. The mods: only here, only there, in another version, by their folders. On the page (five lines
of 44 characters, `LanText` 10-12 and 21-22) the first sentence always, then what to do and the cause while they fit
(`fit`); the log and `logs\mp-refusals.txt` get every file with both sides' sizes, hashes and states, and the
editions and languages of both. After a refusal the page has a row MAKE A PROBLEM REPORT (`LanReport`, 192;
setup.md "Problem reports"), until a match starts - the joiner's pages and the host's waiting page alike (there
below CANCEL, or in place of the waiting line when three addresses fill the page): the fault may be the host's copy.

Not checked in the game yet (2026-12-16): the menu's exchange on a local network and through the internet, the
match's, the words on the page in each language, the report's zip; the rig's jobs are in changes.md 355.

## 14. The pause

A match stops only for both players, at the same step, and goes on at the same step: everything that stops it or
lets it go on travels as a command of the turns (section 6), so both machines run the same rules on the same
commands in the same order and come to the same decision without a word more (the rules are kept per player, so
more players need no other ones). Nothing of the pause is a message of
its own, and the turns never stop: so no new kind of wait, timeout or recovery exists - section 5's, 11's and 12's
hold as they are.

**The command.** `C_PAUSE` (protocol 11), no object, one number: 1 the player pressed P, 2 this machine's Esc menu
opened, 3 it closed. Given by `mp_wndproc` (P) and `mp_step` (the menu's `MENU_STATE`, this machine's own, read at
each step: a change becomes a command) into the turn's commands as any other; checked (`owned`: no object, exactly
one raw argument of 1-3) and run at the start of its turn, army 0's first. The army is the machine it came from
(section 6). A hostile game can send it at any rate: each one only moves the rules below one step, and a pause still
needs every other player's P.

**The rules** (`mp_pause.h`, the same on every machine, counted in turns - 64 ms of wall time at the match's pace,
whatever its speed). They are kept per player - asking, the time of the ask, the wait after one, the menu open -
by the player's index (today the army), for `players` active players; nothing in them counts two:
- P with nothing of this player's asked: this player asks. An ask stands 234 turns (15 s); not answered, it lapses.
- When every active player asks, the match pauses ("by consent"); the asks are spent.
- P while this player asks: the ask is withdrawn.
- After a lapse or a withdrawal the player's own next ask is not taken for 156 turns (10 s): no ask after ask.
  Joining another player's ask is never too soon.
- P during a pause by consent: the pause ends in 47 turns (3 s, "going on in 3, 2, 1"); P meanwhile does nothing.
- Every active player's Esc menu open: the match pauses; one of them closed: it goes on at once (that player plays,
  the others are still in the menu). Asks and a pause by consent go their own way meanwhile; the match is held while
  either holds it.
- None of it after the match is decided (`OVER`): there is nothing left to hold, and a C_PAUSE then is left out on
  both.

**What the hold is.** The turns go on (a packet every 4 steps, the chat in between, the step's hash compared - a
pause that differed would show as a DESYNC), and so does the picture; the world does not move:
- `GameWorld_Run` updates only the menu's objects (the engine's own branch for a paused game, 0x423afb, taken also
  while the match is held), not the world's;
- the script's main runs only `MenuEnd()` and `MenuTact()` (the call at 0x4236fb, by the functions' symbols): the
  Esc menu and the end screen work, the map's logic (`PvpTact`, `GameTact`, a map's own) does not run;
- the game time: the engine's own pause, `World_Pause` at the hold's start and `World_Resume` at its end - the clock
  runs meanwhile (the menu's delays read it) and is put back with every object's time when the hold ends, so the
  match goes on as if no time had passed: no factory's queue, no unlock of a map rule, no arrival moved on. The
  engine's pause flag itself (0x10) is not left set: it would leave out every player's input;
- the wind (`determinism.cpp`'s squall step) and the rain's drops stand; the world's sounds are stopped once
  (`StopSFX(-1)`, as the single game's menu does).

**Input in a hold.** The player's input runs as ever: the camera, the zoom, the minimap, the selection, the mouse's
hints, the chat, the Esc menu, F1. A selection and a bar slot are commands that run in a hold; any other command a
player gives in it becomes none ("No orders during the pause" for a moment; a click that only selects says nothing).
A command can still come to its turn in a hold: the turns between an order and its turn are DELAY (section 5), and
a hostile game may send anything. So each command of a turn in a hold is judged by the turn it was sent in (its turn
less DELAY), the same on both machines: one sent before the hold began (the player did not see it yet) is kept and
runs, in its order, at the turn the hold ends - not in the hold, where an order that started a factory or a timer
would count the time the clock is put back; one sent after it is left out (a `REJECT` line, "the match is paused" under it). A `C_PAUSE` has its `X`
line as any command that ran.

**Recovery, leaving, the end, the 60 s.**
- A connection lost in a hold is made again as any other (section 12): the turns stand while it is, and with them
  every count above (an ask, the 3 s); after `RESUMED` the hold goes on where it was. The lost connection's small
  window and its way out are there as ever; the two waits do not wait for each other.
- Leaving in a hold: the Esc menu works in it, so its way out does, and the window's close; both send `BYE`, and the
  other game ends with "The other player left the match.", held or not. A killed game sends none: the other makes
  the connection again until its tries are used up (section 12). A hold has no limit of its own: either player can
  always leave.
- The end of a match cannot come in a hold (the map's logic that decides it does not run), and no hold begins after
  it (above). The end screen's `Pause(1)` is the engine's own, as before.
- The 60 s limit (section 5) is a turn's packet that does not come; in a hold the packets go every turn, so a hold
  of any length never meets it.
- Single game: nothing changes. P there is what it was (nothing outside the developer's build list, `dokeys.lgc`).
  In a match the P key's press and character are taken before the game sees them; in the chat's line P is a letter.

**On the screen** (`mp_draw_pause`, drawn with the chat over the picture and over the Esc menu): in a hold PAUSE in
large letters at the bottom centre, above the chat's lines however many there are (and the line being written), the
chat itself above the state bar at every interface size - and while this machine's Esc menu is open (the state bar
hidden) at the very bottom of the picture, under the menu's panel and its CONTINUE button and clear of the minimap's
corner, which stays (a row too wide is wrapped), the chat's lines then above it -, and a line under it - "P: go on", "Going on in 3", "Both
players are in the menu" -; otherwise the asks ("The other player asks for a pause - P: agree", "You asked for a
pause - P: withdraw") and "The other player is in the menu". The texts are the packs' `MpPause*` keys of `[Editor]`;
the keys' card has the P row in a match. The log: `PAUSE ask`, `PAUSE lapsed`, `PAUSE withdrawn`, `PAUSE held turn
<n> step <s> (consent | menus)`, `PAUSE count turn <n>`, `PAUSE go on turn <n> step <s> after <k> turns, <m> commands
kept`.

**More than two players.** The wire carries the pause as any command: its player is the command's army byte, which
the receiver sets from the machine it came from (up to 255), and the rules index by it up to `MAX_PLAYERS` (8). What
still assumes two, and would change with a third machine (not changed now):
- the turns: one connection and one other machine's packet a turn, merged as army 0's then army 1's (`mp_step`,
  `exchange`, `read_packet`, the recovery's one connection and `RESUME`);
- `g_army` as 0 or 1 (`& 1` at the start), `owned()` refusing an army above 1, `1 - g_army` as "the other" in the
  interface's tests (section 7) and the enemy bits of `factions.cpp`;
- `g_pause.players = 2` at the level's start, and the words "the other player" on the screen (asks, the menu, the
  chat's "Opponent");
- the scripts' match: `PvpSide`, `pvp_result` of two armies, `share_build_lists` of armies 0 and 1, the hit points
  of armies 0, 1 and 3 in `PvpInit`;
- the handshake: one Hello each way, one peer of the menu.

**No darkening under the menu.** The single game darkens the map while its Esc menu is open by the map's
light (`SetGamma`), which the logic reads back (section 8): a match's menu leaves the light alone, and the map
keeps its colours under it. (A darkening painted into the palettes alone was tried and taken out: the objects
turned green while the ground kept its colours, seen in the rig 2026-12-17.)

## 15. Every player's own options

Each player keeps their own settings in a match - the mouse buttons, the interface, the sound, the minimap and the
rest - and a setting may change only what that player sees, hears, or how their keys and buttons are read: never
the simulation, the step's hash or a message of the match. That is what lets two players (and later more) set
them each their own way. Where an option must be the same for all, the handshake compares it or the match sets it
aside. Checked 2026-12-17; the two tests below keep it so for options added later.

| Option | Where it is kept | Who reads it | Ends in |
|---|---|---|---|
| Sound and music volume (OPTIONS page, main menu's page) | registry Players `sound`, `music` (0-29) | the pages (`SetSound` / `SetMusic`), `MenuTact`'s first step (skipped variables), `sound_volumes.cpp` at a level's load | sound |
| Swap the mouse buttons (both pages) | Players `mouse_swap` | `InitDefault` at the level's start and the page: `SetMouseClick` - which physical button is the engine's first (`g_inputFirstButtons` 0x47b1c8, read by `Mouse_HandleMessage`) | input (below) |
| Interface size, editor's interface size (both pages) | Players `InterfaceScale`, `EditorInterfaceScale` | `interface_scale.cpp` | view: the interface's pictures and the state bar's tiles are interface objects, outside the hash, their random draws the drawing's |
| Minimap size | Players `MinimapSize` | `minimap.cpp` | view |
| Overlapping shadows | Players `MergedShadows` | `shadow_stencil.cpp` | view |
| Flashes (517) | Players `Flashes` | `side_flash.cpp`: how bright EFF_NUKE's quads are drawn; the script's call, the effect's start and length (`GetEffectState`) and the random draws that time a storm's lightning are the simulation's and stay | view |
| Processor cores | Players `Cores` | `thread_pool.cpp`, whose only users are the map editor's ground loops | the editor; never a match |
| State bar on or off | Players `pstatebar<n>` | `InitDefault`, the menus (`SetStateBar`) | view |
| Difficulty | Players `d<n>` | `GetDifficulty` | nothing in a match: it answers 2 there (`basefunctions.lgc`), and `PvpInit` sets the same hit points for both armies |
| Player's name, scores, rank, campaign place | Players `p<n>`, `pd`, `l`, `r`, `s`, `c`, `campaign`, `campaign_place` | the main menu, the end screen (after the result), `InitDefault` writes the campaign place | the menus; never read by the logic |
| Resolution, full screen, colour depth, device, window's place (launcher, engine) | `ScreenX`, `ScreenY`, `FullScreen`, `BPP`, `Device`, `WindowPositionX/Y` | `World_Construct`, `Graphics_Init`, `resolutions.cpp` | view (a bigger view draws more, from the drawing's own random numbers: `draw_random.cpp`) |
| Drawing layer (launcher) | `DrawLayer`, `GraphicsApi` | `draw_gateway.cpp` | view: a match of two layers stays the same (mp-test) |
| Frame limit, FPS counter (launcher) | `FrameLimit`, `FpsCounter` | `frame_limit.cpp` | view: a match's frame is 16 ms whatever the limit (section 5) |
| Low detail, triple buffer, high-quality sound (engine; not shown) | `LowDetail`, `TripleBuffer`, `SoundHighQuality` | `Graphics_Init`, `World_Construct` | view / sound (LowDetail is tested nowhere but at its read) |
| Language (launcher) | `Language` | `language.cpp` | compared: texts are shown only, the packs' scripts are compared by their logic (section 3) |
| Mods on (launcher) | `Mods` | `mods.cpp` | compared: the mods in use are part of the Hello |
| Cheat keys, all missions open (launcher) | `Cheats`, `UnlockMissions` | `options.cpp` | set aside: a match's scripts always get the off files |
| Updates (launcher) | `Update*` | `update_check.cpp` | the launcher |
| Zoom's glide, limit, filter (test values) | `ZoomGlide`, `ZoomMaxPixels`, `ZoomFilter` | `zoom.cpp`, `zoom_view.cpp` | view |
| The editor's settings | `Editor*`, `EditorProfile` | the editor | the editor; never a match |
| The engine's debug keys | `objects.res`'s constants (DebugMode), not the player's | `GameWorld_Run` | compared: `objects.res` is part of the Hello |
| Keys (hotkeys) | - | the input phase | the camera, the zoom, the minimap, the chat, F1 and the Esc menu are the view; every order - selection, the bar's numbers, R, D, Space, the factory's F-keys, P - becomes a command (section 6) or is left out; the speed keys are taken back every step (section 5) |

**The mouse buttons in a step.** The swap only tells `Mouse_HandleMessage` which physical button sets the engine's
INPUT_FIRST and which INPUT_SECOND. The local player's `Player_HandleInput` reads those two in the input phase, and
the world functions it calls are intercepted there (section 6): a command carries the object, the point, the order -
never a button - so a click of the swapped button makes the same command the unswapped one makes. The other
player's `Player` is a computer's on this machine (it reads no mouse), the cursor's picture (`Cursor_SetCursor`) is
the view, the flagman is set by `C_FLAGMAN` alone, and no script of the simulation reads the input in a match
(`DoKeys` returns at once; the test below). The menus take the physical buttons whatever the swap: `Menu_Update`
turns the left button's click into `MenuLClick` (bit 0 of the mouse's buttons) and the right one's into `MenuRClick`,
and every page of the game reads `MenuLClick` (`MenuVid`). So after the swap the settings' row SWAP MOUSE BUTTONS
still answers the left button, as every menu does, and switches back with it; a right click on it does nothing (seen
in the rig, 2026-12-17) - in the single game alike. A player can always switch it back.

**Kept so for what comes later.**
- `tools/test_player_options.py` (CI) finds the options by itself: the names the settings pages write (`SetReg` of
  our scripts, and the original's three), and the registry names LocoFix reads or writes. Every place in LocoFix
  that names one must be in its `READERS` with what it does with it; a new option, or an old one read in a new place,
  fails until that is said - after checking it.
- `tools/test_script_view_vars.py` (CI; with `--game` on a built game) follows the PvP levels' call graphs as a match
  compiles them (`#ifdef PVP` decided, code after a body's first `return` left out): a new global of the OPTIONS
  page is hashed unless skipped, a skipped one may not be read by the simulation, and a simulation function that
  calls a script function reading this machine's state (determinism-rules.md rule 14: `GetReg` - every option -,
  the input, the screen, files ...) fails unless `LOCAL_READS` says why its answer does not reach the match.

**A proposal, not done:** the skip list could become a rule for the OPTIONS page: every script global whose name
begins with `opt_` skipped by its prefix (`sv_skipped` in `determinism.cpp`), as all of `optfields.lgc`'s already
do. The risk is small and checked: the test fails when the simulation reads a skipped name, and `opt_` is used by
nothing else. The Esc menu's and the end screen's older names (`menu_*`, `MENU_*`, `curr_page` ...) share no prefix
and would stay listed. A marked block (every global between two marker variables skipped by its symbol's index)
would cover those too, but depends on the order the compiler meets the includes - more to get wrong.
