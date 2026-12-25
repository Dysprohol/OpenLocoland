r"""Test that the network match's hash never takes a script variable of one machine's own interface.

    python tools\test_script_view_vars.py [--game <game folder>]

A match hashes every global int variable of the level's script each step (determinism.cpp write_step, the "sv" of
mp_det.txt), but for the names in mp.cpp's LOCOFIX_DET_SVSKIP: the Esc menu, the end screen, the music, the
registry's player - variables of this machine's own, which the other machine does not have the same. One that is
hashed and set by the interface is a desync as soon as one player opens it (opt_cores of the OPTIONS page, missing
from the list until changes.md 358: every match whose player opened the settings ended). So:

- without --game (CI): every global int variable the repository declares in the scripts - our own .lgc files and
  the added lines of the game's scripts' patches - is in LOCOFIX_DET_SVSKIP or in SHARED below with the reason it is
  hashed on purpose; a new one in neither fails, to be put in one of them;
- with --game (a built game: the game's own scripts too), for the level of every map of maps\pvp.lst, the script's
  functions as a call graph: the interface's functions are those reached only from MenuTact() and MenuEnd() (the
  Esc menu and the end screen, which a match's main() calls for this machine's own screen); every function reached
  from anything else - the map's main, GameTact, PvpTact, the engine's events - is the simulation's. Then
    1. a hashed variable the interface's functions write is a desync waiting to happen: it must be skipped, or in
       SHARED with the reason it is the same on both machines;
    2. a skipped variable the simulation reads would let one machine's interface steer the match: none may be;
    3. every global int of the interface's files (INTERFACE_FILES) is skipped or in SHARED;
    4. an `iff` that only the interface runs (its bytecode change is hashed) is one machine's: none may be;
    5. a function of the simulation that calls a script function reading this machine's own state - the input, the
       screen, the registry (every option a player sets), files ... (determinism-rules.md rule 14) - fails unless
       LOCAL_READS says why the answer does not reach the match: a new option read by the logic is found by itself.
  The text is read as a match compiles it: `#ifdef PVP` / `#ifndef PVP` decided, every other #ifdef with both
  branches, and what follows a function body's first `return` left out (DoKeys and DepoFree return at once in a
  match) - so the graph has every edge the compiled script can have (more, never fewer).
Exit code 1 when a check fails.
"""
import argparse
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
MP_CPP = os.path.join(REPO, "src", "LocoFix", "mp.cpp")
SCRIPTS = os.path.join(REPO, "game", "maps", "script")

# The files that hold this machine's own interface: the Esc menu and its OPTIONS page, the end screen, the menus'
# globals in constants.lgc, the developer keys (dokeys.lgc returns at once under PVP).
INTERFACE_FILES = ["menutact.lgc", "optfields.lgc", "menuend.lgc", "constants.lgc", "dokeys.lgc"]
VIEW_ENTRIES = ["MenuTact", "MenuEnd"]   # a match's main() calls them for this machine's screen alone

# Hashed on purpose: the same on both machines, with the reason.
SHARED = {
    # constants.lgc
    "this_depo_capture": "the simulation's: set by the factories' events",
    "enemy_depo": "the simulation's: set by the factories' events",
    # ai_default_event.lgc
    "fort_hosts_n": "the simulation's: a fort's or mining plant's capture (F162_0) fills it from the map's objects",
    # armies.lgc
    "foes_said_at": "FoesSay (the goals' block) sets it from GetTime(), the simulation's time: the same on both machines; only a log line reads it",
    # menutact.lgc
    "BuildMode": "dokeys.lgc's Shift+B list alone sets it, and dokeys.lgc returns at its start under PVP: 0 on both",
    # dokeys.lgc: the developer keys, never in a match (dokeys.lgc returns at its start under PVP)
    "BuildModeText1": "dokeys.lgc, never run in a match", "BuildModeText2": "dokeys.lgc, never run in a match",
    "BuildModeText3": "dokeys.lgc, never run in a match", "BuildModeText4": "dokeys.lgc, never run in a match",
    "BuildModeText5": "dokeys.lgc, never run in a match", "BuildUnit": "dokeys.lgc, never run in a match",
    "BuildTime": "dokeys.lgc, never run in a match", "aidebug_mode": "dokeys.lgc, never run in a match",
    "ai_log_debugmode": "dokeys.lgc, never run in a match", "BuildModVid": "dokeys.lgc, never run in a match",
    "BuildModPage": "dokeys.lgc, never run in a match", "BuildModX": "dokeys.lgc, never run in a match",
    "BuildModY": "dokeys.lgc, never run in a match", "BuildModHeld": "dokeys.lgc, never run in a match",
    "BuildSide": "dokeys.lgc, never run in a match", "BuildTook": "dokeys.lgc, never run in a match (LocoFix's wrapper "
    "passes a match's input through untouched, mods.cpp HandleInput_build)", "BuildGroup": "dokeys.lgc, never run in a match",
    "BuildPlace": "dokeys.lgc, never run in a match", "BuildPlaceText": "dokeys.lgc, never run in a match",
    "PrintDebug_text": "debug_functions.lgc's PrintDebug: shows only under aidebug_mode, never set in a match",
    "PrintDebug_strnum": "debug_functions.lgc's PrintDebug: shows only under aidebug_mode, never set in a match",
    # the match's own (pvp_on.lgc, pvp_tact.lgc)
    "option_pvp": "the match's switch, the same on both", "option_armies": "armies.lgc's last declaration, a constant",
    "option_pvp_tact": "the match's rules, the same on both",
    "pvp_result": "the match's result, computed by the shared script on both", "pvp_check_time": "the result's timer, game time",
    # armies.lgc ModLists (578): the mods' new types with a base, from the merged types - the same mods on both sides
    "mod_base_n": "armies.lgc ModLists: how many new types have a base, from the same merged mods on both machines",
    # the launcher's options as the scripts get them: a match's scripts get the "off" files whatever the options say
    "option_cheats": "cheats.lgc: a match always gets the off file (options.cpp)",
    "option_unlock_all": "unlock.lgc: the main menu's, a match always gets the off file (options.cpp)",
    "menus_lgc": "maps\\script\\menus.lgc's guard, a constant",
}
# Our own script files whose globals are all the simulation's (wholes*.lgc: the wholes' logic, wholes.cpp).
SHARED_FILES = {"wholes.lgc": "the wholes' logic (wholes.cpp), the simulation's"}
# A skipped variable a function of the simulation reads, reviewed: {name: {function: why that does not reach the match}}.
READ_BY_SIMULATION = {
    "MusicFileNumber": {"GameTact": "only which music file plays next (PlayMusicFile): sound alone"},
    "end": {"Rain": "end leaves 0 only at the match's result, on both machines at the same step (PvpTact: Win 1, Loose 2), "
                    "and the hashes are no longer compared from then on (OVER)",
            "SetDayNightGamma": "as for Rain"},
    "pvp_shown": {"PvpTact": "set only there, at the result, on both machines at the same step"},
}
# Functions nothing calls in a level - neither a script nor the engine nor LocoFix: no root of the simulation.
NEVER_CALLED = {
    "DeletePlayer": "the main menu's players page (its twin in menu.lgc is the one used)",
    "CreateCreditsMenu": "the Esc menu's page has no credits; nothing calls it",
    "CreateExitMenu": "nothing calls it",
    "InstantWin": "nothing calls it (ImmediateWin is the one used, outside a match)",
}
# The script functions (extern numbers) that read this machine's own state - determinism-rules.md rule 14: the
# input, the screen, the camera, the menu under the cursor, the light, the registry (every option the player sets),
# files, strings.ini, the music, mods, campaigns.
LOCAL_EXTERNS = ({66, 71, 104, 105, 108, 109, 110, 111, 115, 118, 119, 120, 122, 123, 125, 126, 143, 145, 147, 148,
                  222, 223, 244, 245, 202, 203} | set(range(174, 180)) | set(range(182, 186)) | set(range(220, 228)) |
                 set(range(232, 239)))
# Such a call in the simulation, reviewed: {function: {extern: why its answer does not reach the match}}.
_DEVKEYS = "dokeys.lgc's developer keys: reached only from DoKeys, which returns at its start in a match"
_LIGHT = ("the map's light: in a match only the logic sets it (the Esc menu leaves it alone, its darkening is a "
          "picture only - lockstep-design.md sections 8 and 14), the same on both machines")
_VIEW_BAR = "the state bar shown or not for this player (SetStateBar): the view"
_NOBODY = "nothing in a level calls it (the main menu's players page / an old helper)"
_TEXT = "a text of strings.ini for a message's line or a printed text: shown only"
LOCAL_READS = {
    "BuildModClick": dict.fromkeys(["ModBoxWidth", "MouseScreenX", "MouseScreenY", "ScreenX", "ScreenY"], _DEVKEYS),
    "BuildModShow": dict.fromkeys(["ScreenX", "ScreenY"], _DEVKEYS),
    "BuildCount": {"ModVehicle": _DEVKEYS},
    "BuildMake": {"ModVehicle": _DEVKEYS},
    "BuildOpen": dict.fromkeys(["GetInputX", "GetInputY", "ScreenX", "ScreenY"], _DEVKEYS),
    "BuildPick": dict.fromkeys(["ScreenX", "ScreenY"], _DEVKEYS),
    "BuildPlacing": dict.fromkeys(["GetInputState", "GetInputX", "GetInputY", "GetKey"], _DEVKEYS),
    "CheatChangeArmy": {"Flagman": _DEVKEYS},
    "CheatExplodeAt": {"GetSpriteScr": _DEVKEYS},
    "CheatRepair": {"Flagman": _DEVKEYS},
    "Explode": dict.fromkeys(["GetInputX", "GetInputY", "GetSpriteScr"], _DEVKEYS),
    "ChangeFonarState": {"GetGamma": _LIGHT},
    "Rain": {"GetGamma": _LIGHT},
    "SetDayNightGamma": {"GetGamma": _LIGHT},
    "GammaIntensive_print": {"GetGamma": "a debug print of the light, shown only; " + _LIGHT},
    "Loose": {"GetGamma": "the end screen's own fade, after the match's result (OVER: no longer compared)"},
    "DownDiffPlayer": dict.fromkeys(["DelReg", "GetReg", "SetReg"], _NOBODY),
    "UpDiffPlayer": dict.fromkeys(["DelReg", "GetReg", "SetReg"], _NOBODY),
    "MenuSelectVid": {"MenuNVidUnderCursor": _NOBODY},
    "F262_15": {"GetString": _TEXT},
    "F263_15": {"GetString": _TEXT},
    "Message": {"GetString": _TEXT},
    "GameTact": {"IsPlayMusic": "which music file plays next (MusicFileNumber, skipped from the hash): the sound only"},
    "GetRegDefaultPlayer": {"GetReg": "the registry's player, for the state bar: " + _VIEW_BAR},
    "GetRegStateBar": {"GetReg": _VIEW_BAR},
    "SetRegStateBar": {"SetReg": _VIEW_BAR},
    "InitDefault": {
        "GetReg": "the mouse swap (SetMouseClick: which physical button is the first - the commands made from it are "
                  "the same) and the state bar (" + _VIEW_BAR + "); the difficulty (GetDifficulty) is 2 in a match",
        "SetReg": "the player's campaign place written to this machine's registry, never read in the level",
        "CampaignOfLevel": "the player's campaign place written to this machine's registry, never read in the level",
        "CampaignMissionOfLevel": "the player's campaign place written to this machine's registry, never read in the level",
        "SetStateBar": _VIEW_BAR,
    },
    "PrintObjectives": dict.fromkeys(["FOpen", "FRead", "FEof", "FClose"], "the map's objectives file, printed: shown only"),
    "PrintTime": dict.fromkeys(["GetInputX", "GetInputY"], "a debug print of the time at the cursor: shown only"),
    "ScrollLock": {"GetScrollType": "the camera's scroll type: the view"},
    "SetAutoScroll": {"GetScrollType": "the camera's scroll type: the view"},
    "SetPositionCenter": dict.fromkeys(["ScreenX", "ScreenY"], "the camera's place: the view"),
    "train_print": {"Flagman": "the AI's debug print (TrainsTact: no AI in a match)"},
}
# The `iff`s of MenuTact's and MenuEnd's own bodies, reviewed: MenuTact's one reads the registry's volumes at its first
# step, run by both machines alike.
IFF_IN_ENTRIES = {"MenuTact": 1}


def svskip():
    """The names of mp.cpp's LOCOFIX_DET_SVSKIP."""
    src = open(MP_CPP, encoding="utf-8").read()
    at = src.find('{"LOCOFIX_DET_SVSKIP",')
    end = src.find("}}", at)
    if at < 0 or end < 0:
        sys.exit("mp.cpp: no LOCOFIX_DET_SVSKIP")
    text = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', src[at:end])[1:])
    return {n for n in text.split(",") if n}


# ---- the script's text ----

def strip(text):
    """Comments and string literals out, the lines kept."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * text.count("\n", i, j))
            i = j
        elif c == '"':
            j = i + 1
            while j < n and text[j] not in '"\n':
                j += 2 if text[j] == "\\" else 1
            out.append('""')
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def pvp_text(text):
    """The text as a match compiles it: `#ifdef PVP` / `#ifndef PVP` blocks decided (PVP is defined), their lines kept
    as empty ones; every other #if left with both branches (more edges, never fewer)."""
    out, stack = [], []   # stack: True for a PVP block, with whether its branch is taken; None for another block
    for line in text.split("\n"):
        s = line.strip()
        m = re.match(r"#\s*(ifdef|ifndef)\s+(\w+)", s)
        if m:
            stack.append((m.group(1) == "ifdef") if m.group(2) == "PVP" else None)
            out.append("" if m.group(2) == "PVP" else line)
            continue
        if re.match(r"#\s*else\b", s) and stack:
            if stack[-1] is not None:
                stack[-1] = not stack[-1]
                out.append("")
            else:
                out.append(line)
            continue
        if re.match(r"#\s*endif\b", s) and stack:
            out.append("" if stack.pop() is not None else line)
            continue
        out.append(line if all(t is not False for t in stack) else "")
    return "\n".join(out)


def live_part(body):
    """A function's body up to its first `return` at the body's own level (DoKeys and DepoFree return at once under
    PVP): what follows is never run."""
    depth = 0
    for m in re.finditer(r"[{}]|\breturn\b", body):
        if m.group(0) == "{":
            depth += 1
        elif m.group(0) == "}":
            depth -= 1
        elif depth == 0:
            # a `return` that an `if (...)` / `else` / `while` on the same statement guards is no return of the body
            before = body[:m.start()].rstrip()
            if before.endswith(")") or re.search(r"\belse$", before):
                continue
            end = body.find(";", m.end())
            return body if end < 0 else body[:end + 1]
    return body


def names_of(decl):
    """The plain names of a declaration list's body ("a=1,b[3]={..},c" -> a, c): arrays are not hashed."""
    level, part, parts = 0, "", []
    for ch in decl:
        if ch in "([{":
            level += 1
        elif ch in ")]}":
            level -= 1
        if ch == "," and level == 0:
            parts.append(part)
            part = ""
        else:
            part += ch
    parts.append(part)
    out = []
    for p in parts:
        m = re.match(r"\s*([A-Za-z_]\w*)\s*(\[)?", p)
        if m and not m.group(2):
            out.append(m.group(1))
    return out


KEYWORDS = {"if", "iff", "while", "for", "switch", "return", "else", "int", "string", "static", "sizeof", "do"}


def parse(text):
    """(globals [name], functions {name: body}) of a script's text (comments and strings stripped first)."""
    text = strip(text)
    globals_, functions = [], {}
    depth, i, start, head = 0, 0, 0, None
    while i < len(text):
        c = text[i]
        if c == "#" and depth == 0 and not text[start:i].strip():
            j = text.find("\n", i)
            i = start = len(text) if j < 0 else j
            continue
        if c == "{":
            if depth == 0:
                m = re.match(r"^\s*([A-Za-z_]\w*)\s*\([^;{}]*\)\s*$", text[start:i])
                head = (m.group(1), i + 1) if m and m.group(1) not in KEYWORDS else None
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                if head:
                    functions[head[0]] = functions.get(head[0], "") + "\n" + text[head[1]:i]
                head = None
                start = i + 1
        elif c == ";" and depth == 0:
            m = re.match(r"^\s*(static\s+)?int\s+(.*)$", text[start:i], re.S)
            if m:
                globals_ += names_of(m.group(2))
            start = i + 1
        i += 1
    return globals_, functions


def locals_of(body):
    found = set()
    for m in re.finditer(r"\bint\s+([^;]*);", body):
        found.update(names_of(m.group(1)))
    return found


def uses(body, name):
    """(writes, reads) of a variable in a function's body: `x=` alone is a write, `x+=`, `x++` both, any other a read."""
    writes = reads = 0
    for m in re.finditer(r"\b%s\b" % re.escape(name), body):
        after = body[m.end():m.end() + 3]
        if re.match(r"\s*\[", after):   # an element: the array is not hashed (and none of these is one)
            reads += 1
            continue
        if re.match(r"\s*=(?!=)", after):
            writes += 1
        elif re.match(r"\s*(\+\+|--|[-+*/%|&^]=)", after) or re.search(r"(\+\+|--)\s*$", body[max(0, m.start() - 3):m.start()]):
            writes += 1
            reads += 1
        else:
            reads += 1
    return writes, reads


# ---- the repository's own declarations (CI) ----

def repo_globals():
    """{name: file} of the global ints the repository declares: our own .lgc files, the added lines of the patches."""
    found = {}
    for path in sorted(glob.glob(os.path.join(REPO, "game", "**", "*.lgc"), recursive=True)):
        if os.sep + "maps.new" + os.sep in path or os.sep + "editions" + os.sep in path:
            continue   # a map's own script: its globals are its logic's (checked with --game for the PvP maps)
        for n in parse(open(path, encoding="latin-1").read())[0]:
            found.setdefault(n, os.path.relpath(path, REPO))
    for path in sorted(glob.glob(os.path.join(SCRIPTS, "*.lgc.patch"))):
        added = "\n".join(line[1:] for line in open(path, encoding="latin-1").read().splitlines()
                          if line.startswith("+") and not line.startswith("+++"))
        # an added line at the top level: a declaration of its own line (the patch's lines inside functions are
        # statements, which parse() never takes for globals when they are no declaration)
        for line in added.splitlines():
            m = re.match(r"^(static\s+)?int\s+(.*);\s*(//.*)?$", line)
            if m:
                for n in names_of(m.group(2)):
                    found.setdefault(n, os.path.relpath(path, REPO))
    return found


def check_repo(skip, failed):
    found = repo_globals()
    for name, path in sorted(found.items()):
        if name in skip or name in SHARED or any(os.path.basename(path).startswith(f[:-4]) for f in SHARED_FILES):
            continue
        failed.append(f"{path}: {name} - hashed in a match and in neither LOCOFIX_DET_SVSKIP (mp.cpp; prove no simulation "
                      "code reads it) nor SHARED (this test; with the reason both machines have it the same)")
    return len(found)


# ---- a game's scripts (--game) ----

def level_files(game, map_rel):
    """The scripts a map's level compiles, as a match compiles them (pvp.lgc as pvp_on.lgc): {path: text}."""
    out, queue = {}, [map_rel[:-4] + ".lgc"]
    while queue:
        rel = queue.pop(0).lower().replace("/", "\\")
        if rel in out:
            continue
        path = os.path.join(game, rel)
        if rel.endswith("\\pvp.lgc"):
            path = path[:-4] + "_on.lgc"
        if not os.path.isfile(path):
            continue
        text = open(path, encoding="latin-1").read()
        out[rel] = text
        for inc in re.findall(r'#include\s*"([^"]+)"', text, re.I):
            queue.append(inc)
            for v in ("_on", "_beside"):
                queue.append(inc[:-4] + v + ".lgc")
    return out


def check_game(game, skip, failed):
    maps = []
    for line in open(os.path.join(game, "maps", "pvp.lst"), encoding="latin-1"):
        line = line.split("=")[0].strip()
        if line and line[0] not in ";#":
            maps.append(line)
    checked = 0
    for map_rel in maps:
        files = level_files(game, map_rel)
        globals_, functions, owner = [], {}, {}
        externs = {}
        for rel, text in files.items():
            g, f = parse(pvp_text(text))
            globals_ += g
            for m in re.finditer(r"\bextern\s+([A-Za-z_]\w*)\s*\([^)]*\)\s*(\d+)\s*;", strip(text)):
                externs[m.group(1)] = int(m.group(2))
            for n in g:
                owner.setdefault(n, rel)
            for name, body in f.items():
                functions[name] = functions.get(name, "") + live_part(body)
        calls = {name: {c for c in re.findall(r"\b([A-Za-z_]\w*)\s*\(", body) if c in functions and c != name}
                 for name, body in functions.items()}

        def reach(roots, blocked):
            seen, stack, via = set(), [(r, r) for r in roots], {}
            while stack:
                f, root = stack.pop()
                if f in seen or f in blocked:
                    continue
                seen.add(f)
                via[f] = root
                stack.extend((c, root) for c in calls.get(f, ()))
            return seen, via

        called = {c for cs in calls.values() for c in cs}
        view, _ = reach(VIEW_ENTRIES, set())
        # the simulation: from every function nobody calls (the map's main, the engine's events - and code that is
        # never run, which can only make it larger), never into the view's entries
        for f in NEVER_CALLED:
            if f in called:
                failed.append(f"{map_rel}: {f}() is called - it is no longer in NEVER_CALLED's place")
        sim, via = reach([f for f in functions if f not in called and f not in VIEW_ENTRIES and f not in NEVER_CALLED],
                         set(VIEW_ENTRIES))
        only_view = view - sim
        ints = set(globals_)
        for name in sorted(ints):
            if name in skip:
                for f in sorted(sim):
                    if name in locals_of(functions[f]):
                        continue
                    _, reads = uses(functions[f], name)
                    if reads and f not in READ_BY_SIMULATION.get(name, {}):
                        failed.append(f"{map_rel}: {name} is skipped but {f}() reads it, reached from {via[f]}() "
                                      f"({owner.get(name)}) - one machine's interface would steer the match, unless "
                                      "READ_BY_SIMULATION says why not")
                continue
            if name in SHARED:
                continue
            for f in sorted(only_view):
                if name in locals_of(functions[f]):
                    continue
                writes, _ = uses(functions[f], name)
                if writes:
                    failed.append(f"{map_rel}: {name} ({owner.get(name)}) is hashed, and the interface's {f}() writes it - "
                                  "add it to LOCOFIX_DET_SVSKIP (and prove no simulation code reads it) or to SHARED")
                    break
            if os.path.basename(owner.get(name, "")) in INTERFACE_FILES and name not in SHARED:
                failed.append(f"{map_rel}: {name} of the interface's {os.path.basename(owner[name])} is hashed and not in SHARED")
        # 4. an `iff` the interface alone runs: the first time its condition holds it writes a jump over its statement
        # (the bytecode is hashed: changes.md 211), on the one machine that opened the menu. MenuTact's and MenuEnd's
        # own bodies run on both machines every step: their `iff`s are checked by hand (IFF_IN_ENTRIES).
        # The end screen's (MenuEnd does anything only once `end` is not 0: at the match's result, after which the
        # hashes are no longer compared - OVER, lockstep-design.md section 8) may have theirs.
        end_only = reach(["MenuEnd"], set())[0] - reach(["MenuTact"], set())[0] - sim
        for f in sorted(only_view - end_only):
            n = len(re.findall(r"\biff\s*\(", functions[f]))
            if n and f not in VIEW_ENTRIES:
                failed.append(f"{map_rel}: the interface's {f}() has {n} iff - its bytecode change would be one machine's")
            elif n and f in VIEW_ENTRIES and n != IFF_IN_ENTRIES.get(f, 0):
                failed.append(f"{map_rel}: {f}() has {n} iff, IFF_IN_ENTRIES says {IFF_IN_ENTRIES.get(f, 0)} - check each new one")
        # 5. the simulation calls a script function that reads this machine's own state (determinism-rules.md rule 14:
        # the input, the screen, the registry - every option of the player -, files, the music ...): its answer differs
        # between the machines. Each such call is reviewed in LOCAL_READS (why its answer does not reach the match);
        # a new one - a new option read by the logic - fails
        local = {n for n, k in externs.items() if k in LOCAL_EXTERNS}
        reads = 0
        for f in sorted(sim):
            for x in sorted({c for c in re.findall(r"\b([A-Za-z_]\w*)\s*\(", functions[f]) if c in local}):
                reads += 1
                if x not in LOCAL_READS.get(f, {}):
                    failed.append(f"{map_rel}: the simulation's {f}() (reached from {via[f]}()) calls {x}(), which reads this "
                                  "machine's own state - its answer must not reach the match; say why in LOCAL_READS or "
                                  "move it to the view")
        checked += 1
        print(f"{map_rel}: {len(files)} scripts, {len(functions)} functions ({len(only_view)} the interface's alone), "
              f"{len(ints)} global ints, {len(ints & skip)} skipped, {reads} reviewed reads of this machine's state")
    return checked


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--game", help="a built game folder: the call graph of every PvP map's level")
    a = p.parse_args()
    skip = svskip()
    failed = []
    n = check_repo(skip, failed)
    line = f"{len(skip)} skipped names, {n} global ints of the repository's scripts"
    if a.game:
        line += f", {check_game(a.game, skip, failed)} PvP levels' call graphs"
    for f in sorted(set(failed)):
        print("FAIL", f)
    print(f"{line}: {'FAILED' if failed else 'all classified'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
