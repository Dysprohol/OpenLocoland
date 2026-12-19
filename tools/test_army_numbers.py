r"""How many places still tie a role to an army's number (docs/dev/armies.md "No army by its number").

An army's number is its colour on the map; what it is in the level - a player's, the computer's, nobody's, whose
enemy - is the roles' table (src/LocoFix/army_roles.cpp). A line that compares an army with a number, or names an
army by a number where a role is meant, is a place that will not follow a map's table. This counts them, the same
way every time, so that the number can be followed down:

- LocoFix (src/LocoFix/*.cpp, *.h; not army_roles.cpp / .h, the table and its defaults, and not the generated
  script_externs_table.h, a list of names with their counts of parameters): the code, and the script text the
  editor writes (the map's runner, in string literals);
- the scripts of the repository (game/maps/script: our files, and the lines our changes add to the game's);
- with --game <built game>: every script of maps\script as the game has it (the game's own lines too) - compared
  with the record then, and kept in it (CI has no built game: there the recorded number is only shown).

What is a place (each match is one; two patterns on the same characters count once):
  an army, or the army bits of an object's flags, compared with a number; "the other army" as 1 - army; a role's
  name that stands for a number (NEUTRAL, PIRATES, and a constant such as ENEMY = 1 with every use of it);
  a literal army given to a variable (g_army = 0) or to a function of an army (army_shows(1)); a list of armies
  written out (MATCH_ARMIES[] = {0, 1}); an army used as a truth value (!g_army);
  near the word army (the line or the two before it): a variable that holds an army under another name compared
  with a number (side, from, to, by, captor, taker, owner, viewer, other, a, b), a choice between literal armies
  (? 0 : 1; not ? 1 : 0, which makes a number of a truth value), a case of a switch;
  the engine's own tests of the army bits - in the bytes a patch expects or writes (test ah,0xc; cmp r32,0x400 /
  0x800 / 0xc00; and r32,3 / cmp al,n; test [r+0x28],r32; Player.army tested for 0; players[0] by its offset
  0x220) and in the assembly of a stub (test ah,0xc; cmp after shr 10 / and 3; [r + 0x220]);
  one of two armies by arithmetic (army ^ 1, & 1, 1 + army, an army made of a number % 3) and a state kept per
  seat of two (x[g_army]), near the word army an array declared for two (x[2]);
  in the scripts also ACT_SET_ARMY with a number and GETSPRITE_ARMY<n>.
It is a count by pattern: it also takes some lines that are no role (a loop bound near the word army), and still
misses an army that travels through a register or a table. It is meant to err on the high side.

    python tools\test_army_numbers.py                  the repository's counts against tools\army_numbers.txt
    python tools\test_army_numbers.py --game build\x   the built game's scripts too, compared as well
    python tools\test_army_numbers.py --list           every counted line, with its number of places
    python tools\test_army_numbers.py --write          tools\army_numbers.txt written from what is there now
    python tools\test_army_numbers.py --narrow         the first count (until 2026-12-18), to compare; no check

The check fails when a file has more of them than tools\army_numbers.txt says (a new place by number), and asks for
the file to be written again when one has fewer, so the record never lags behind.

A line that names an army's number for another reason than a role - the shape of a record in the game's own map
files, say, or the bytes of the engine's own test that a patch takes out and answers from the roles - carries the
words "not a role:" and the reason in its comment. It is not counted, and every such line is printed apart with the
count of what it holds, so that the exemption stays in sight."""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
LOCOFIX = os.path.join(REPO, "src", "LocoFix")
SCRIPTS = os.path.join(REPO, "game", "maps", "script")
RECORD = os.path.join(HERE, "army_numbers.txt")
BASE = {"army_roles.cpp", "army_roles.h"}   # the one place and its table of defaults
# no code and no script: the generated list of the script functions, where "Flagman(1)" is a count of parameters
GENERATED = {"script_externs_table.h"}

COMPARE = r"(?P<op>==|!=|<=|>=|<|>)\s*(?P<n>[0-3])\b"
BOUNDS = {("<", "0"), (">=", "0"), (">", "3"), ("<=", "3")}   # a check of the range, not of a role
# ---- the first count (until 2026-12-18; --narrow gives it still, to compare) ----
# C++: an army compared with a number, the flags' army bits compared, the engine's own tests of them, "the other
# army" of two, a role's name standing for a number
NARROW_CPP = [
    re.compile(r"\barmy\w*(?:\([^()]*\))?\s*\)*\s*" + COMPARE),
    re.compile(r">>\s*10\s*\)\s*&\s*3\s*\)*\s*" + COMPARE),
    re.compile(r"0x[cC]00\s*\)*\s*(?:==|!=)\s*(?:0x)?[0-9a-fA-F]+\b"),
    re.compile(r"\bcmp\s+e?[a-ds][xil],\s*0x(?:400|800|[cC]00)\b"),
    re.compile(r"\b1\s*-\s*\w*army\w*"),
    re.compile(r"\b(?:ARMY_(?:NEUTRALS?|PLAYER|ENEMY|PIRATES)|NEUTRALS?|PIRATES)\b"),
]
# The game's script language: an object's army compared with a number, an army's own variable compared with one,
# a function of an army called with a number, the per-army counts
NARROW_SCRIPT = [
    re.compile(r"(?:ACT_GET_ARMY|act_getarmy)(?:\s*,\s*0\s*,\s*0)?\s*\)\s*\)*\s*" + COMPARE),
    re.compile(r"\b\w*army\w*(?:\[[^\]]*\])?\s*" + COMPARE),
    re.compile(r"\b(?:SetMoney|GetMoney|Flagman|SetFlagman|FirstTrain|NoArmyUnits|AddUnitLimit|GetStatistics|"
               r"SetCleverEnemyAttack|IsNoDepo)\(\s*[0-3]\s*[,)]"),
    re.compile(r"\bVID_COUNT[0-3]\b"),
]
# ---- what the first count missed (added 2026-12-18) ----
# Anywhere in C++: a literal army given to a variable or a function of an army, a list of armies written out, an
# army used as a truth value, and the engine's own tests of the army bits in the bytes a patch expects or writes and
# in the assembly of a stub.
WIDE_CPP = [
    re.compile(r"\b\w*army\w*(?:\([^()]*\))?\s*\)*\s*" + COMPARE, re.I),              # local_army() == 1, g_army != 0
    re.compile(r"(?<!for \()(?<!for \(int )(?<!for \(unsigned )\b\w*army\w*\s*(?<![=!<>])=(?!=)\s*[0-3]\s*[;,)]", re.I),   # g_army = 0; (not a loop over all)
    re.compile(r"\b(?!(?:mp_)?player_army\b)\w*army\w*\(\s*[0-3]\s*[,)]", re.I),      # army_shows(1)
    re.compile(r"\b\w*armies\w*\s*\[\s*\d*\s*\]\s*=\s*\{[^}]*\b[0-3]\b", re.I),       # MATCH_ARMIES[] = {0, 1}
    re.compile(r"!\s*\w*army\b(?!\s*\()", re.I),                                      # !g_army
    re.compile(r"0xF6,\s*0xC[4-7],\s*0x0C\b", re.I),                                  # test ah,0xc: "army 0"
    re.compile(r"0x(?:3D|F[89ABDEF]),\s*0x00,\s*0x0[48C],\s*0x00,\s*0x00\b", re.I),  # cmp r32,0x400 / 0x800 / 0xc00
    re.compile(r"0x83,\s*0xE[0-7],\s*0x03,\s*0x3C,\s*0x0[0-3]\b", re.I),              # and r32,3 / cmp al,n
    re.compile(r"\btest\s+[a-d]h,\s*0x0?[cC]\b"),                                     # asm: test ah,0xc
    # what the second count missed (added 2026-12-18): one of two armies by arithmetic, the
    # two-seat state of a match, players[0] by its offset, and more of the engine's tests in a patch's bytes
    re.compile(r"(?<!>> )(?<!>>)\b\w*army\w*(?:\.c_str\(\))?\s*\)*\s*[\^&]\s*1\b", re.I),   # army ^ 1, atoi(army) & 1 (not a mask's bit: >> army) & 1)
    re.compile(r"\b1\s*\+\s*\w*army\w*", re.I),                                       # 1 + g_army: a result named by one of two
    re.compile(r"\b\w*army\w*\s*(?<![=!<>])=(?!=)[^;]*(?:&\s*1|%\s*[234])\b", re.I),  # army = rand() & 1, ... % 3
    re.compile(r"\[\s*g_army\s*\]"),                                                  # a state kept per seat of two
    re.compile(r"\bWORLD_PLAYERS\s*\)"),                                              # players[0]: the array read at its base
    re.compile(r"\[\s*e[a-ds][xi]\s*\+\s*0x220\s*\]", re.I),                          # asm: [ecx + 0x220], players[0]
    re.compile(r"0x20,\s*0x02,\s*0x00,\s*0x00\b", re.I),                              # ... in bytes: the offset 0x220
    re.compile(r"0x85,\s*0x[4-7][0-9A-F],\s*0x28\b", re.I),                           # test [r+0x28],r32: the flags' army bits
    re.compile(r"0x0C,\s*0x85,\s*0xC[09]\b", re.I),                                   # mov r,[r+0xc] / test r,r: Player.army is 0
]
# In C++ only near the word army (the line or the two before it): a variable that holds an army under another name
# compared with a number, and a choice between literal armies.
NEAR_ARMY = re.compile(r"army|>>\s*10\s*\)*\s*&\s*3\b|0x[cC]00\b", re.I)
WIDE_NEAR = [
    re.compile(r"\b(?:side|from|to|by|captor|taker|owner|viewer|other|enemy|foe|whose|who|a|b)\s*\)*\s*" + COMPARE),
    re.compile(r"\?\s*(?!1\s*:\s*0\b)[0-3]\s*:"),     # ... ? 0 : 1 (not ? 1 : 0, a truth value made a number)
    re.compile(r"(?:mp_on\(\)|army\w*)[^?;]*\?(?!\s*1\s*:\s*0\b)[^?;]*:\s*[0-3]\s*[;),]", re.I),   # mp_on() ? ... : 0

    re.compile(r"\bcase\s+[0-3]\s*:"),                # a switch over an army
    # an array declared for two armies: int x[2]; std::vector<void*> engines[2], depots[2]; (not a use: a[2])
    re.compile(r"^\s*(?:static\s+|const\s+|constexpr\s+)*(?:std::\w+(?:<[^;>]*>)?|int|bool|unsigned|void\s*\*|char|float|u?int\d+_t)"
               r"\s*\**\s*[A-Za-z_]\w*\s*\[\s*2\s*\]"),
]
# In a stub's assembly only after the army was taken out of the flags (shr 10 / and 3 on the line or the two before).
NEAR_SHIFT = re.compile(r"\bshr\s+\w+,\s*(?:10|0xa)\b|\band\s+\w+,\s*3\b", re.I)
WIDE_SHIFT = [re.compile(r"\bcmp\s+(?:e?[a-d]x|[a-d]l),\s*[0-3]\b")]
# A constant that names an army by its number (constexpr int ENEMY = 1): its line and every use of the name in the file.
ARMY_CONSTANT = re.compile(r"\bconst(?:expr)?\s+(?:unsigned\s+|u?int(?:32_t)?\s+)+((?:ARMY_)?(?:PLAYER|ENEMY|NEUTRALS?|PIRATES|OURS|"
                           r"GREEN|RED|YELLOW|BLACK)(?:_ARMY)?)\s*=\s*[0-3]\s*[;,]")
WIDE_SCRIPT = [
    re.compile(r"\bACT_SET_ARMY\s*,\s*[0-3]\b"),
    re.compile(r"\bGETSPRITE_ARMY[0-3]\b"),
]
NARROW = False   # --narrow: the first count alone
STRING = re.compile(r'"((?:[^"\\]|\\.)*)"')
NOT_A_ROLE = "not a role:"


def code_of(line):
    """The line without its // comment (a // inside a string literal stays)."""
    out, in_string, i = [], False, 0
    while i < len(line):
        c = line[i]
        if in_string:
            out.append(c)
            if c == "\\" and i + 1 < len(line):
                out.append(line[i + 1])
                i += 1
            elif c == '"':
                in_string = False
        elif c == '"':
            in_string = True
            out.append(c)
        elif line.startswith("//", i):
            break
        else:
            out.append(c)
        i += 1
    return "".join(out)


def spans(text, patterns):
    """The places of the text the patterns take (start, end), a range check left out."""
    out = []
    for p in patterns:
        for m in p.finditer(text):
            groups = m.groupdict()
            if (groups.get("op"), groups.get("n")) not in BOUNDS:
                out.append(m.span())
    return out


def hits(text, patterns, more=()):
    """How many places: the patterns' matches, and those of `more` that do not lie on one already counted."""
    taken = spans(text, patterns)
    for s in spans(text, more):
        if not any(s[0] < t[1] and t[0] < s[1] for t in taken):
            taken.append(s)
    return len(taken)


def script_hits(text):
    return hits(text, NARROW_SCRIPT, () if NARROW else WIDE_SCRIPT)


def count_cpp(path, exempt=None):
    found = []
    lines = open(path, encoding="utf-8", errors="replace").read().split("\n")
    codes = [code_of(line) for line in lines]
    names = set() if NARROW else {m.group(1) for code in codes for m in ARMY_CONSTANT.finditer(code)}
    constant = re.compile(r"\b(?:" + "|".join(sorted(names)) + r")\b") if names else None
    for n, line in enumerate(lines, 1):
        code = codes[n - 1]
        strings = STRING.findall(code)
        bare = STRING.sub('""', code)
        more = []
        if not NARROW:
            more = list(WIDE_CPP)
            if constant:
                more.append(constant)
            if any(NEAR_ARMY.search(c) for c in codes[max(0, n - 3):n]):
                more += WIDE_NEAR
            if any(NEAR_SHIFT.search(c) for c in codes[max(0, n - 3):n]):
                more += WIDE_SHIFT
        k = hits(bare, NARROW_CPP, more)
        for s in strings:   # the script text the editor writes
            k += script_hits(code_of(s.replace('\\"', '"')))
        if not k:
            continue
        if NOT_A_ROLE in line:
            if exempt is not None:
                exempt.append((n, k, line.strip()))
            continue
        found.append((n, k, line.strip()))
    return found


def count_script(lines, exempt=None):
    found = []
    for n, line in lines:
        k = script_hits(code_of(line))
        if not k:
            continue
        if NOT_A_ROLE in line:
            if exempt is not None:
                exempt.append((n, k, line.strip()))
            continue
        found.append((n, k, line.strip()))
    return found

def script_lines(path):
    text = open(path, encoding="latin-1").read().split("\n")
    if path.endswith(".patch"):   # the lines our change adds
        return [(n, line[1:]) for n, line in enumerate(text, 1) if line.startswith("+") and not line.startswith("+++")]
    return list(enumerate(text, 1))


def repository(exempt):
    counts = {}
    for name in sorted(os.listdir(LOCOFIX)):
        if name.endswith((".cpp", ".h")) and name not in BASE and name not in GENERATED:
            mine = []
            counts["src/LocoFix/" + name] = count_cpp(os.path.join(LOCOFIX, name), mine)
            exempt += [("src/LocoFix/" + name, n, k, line) for n, k, line in mine]
    for name in sorted(os.listdir(SCRIPTS)):
        if name.endswith((".lgc", ".patch")):
            mine = []
            counts["game/maps/script/" + name] = count_script(script_lines(os.path.join(SCRIPTS, name)), mine)
            exempt += [("game/maps/script/" + name, n, k, line) for n, k, line in mine]
    return {k: v for k, v in counts.items() if v}


def game(folder):
    counts = {}
    scripts = os.path.join(folder, "maps", "script")
    for name in sorted(os.listdir(scripts)):
        if name.endswith(".lgc"):
            found = count_script(script_lines(os.path.join(scripts, name)))
            if found:
                counts["built/maps/script/" + name] = found
    return counts


def total(counts):
    return sum(k for found in counts.values() for _, k, _ in found)


def read_record():
    record = {}
    if os.path.isfile(RECORD):
        for line in open(RECORD, encoding="ascii"):
            line = line.split("#")[0].strip()
            if line:
                number, name = line.split(None, 1)
                record[name] = int(number)
    return record


def main():
    global NARROW
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")   # the game's scripts hold text of other code pages
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--narrow", action="store_true")
    args = parser.parse_args()
    NARROW = args.narrow
    exempt = []
    counts = repository(exempt)
    per_file = {name: sum(k for _, k, _ in found) for name, found in counts.items()}
    if args.list:
        for name, found in counts.items():
            for n, k, line in found:
                print(f"{name}:{n}: {k} {line[:150]}")
    locofix = sum(v for k, v in per_file.items() if k.startswith("src/"))
    scripts = sum(v for k, v in per_file.items() if k.startswith("game/"))
    print(f"army by number{' (the first, narrow count)' if NARROW else ''}: LocoFix {locofix} in "
          f"{sum(k.startswith('src/') for k in per_file)} files, the repository's scripts {scripts} in "
          f"{sum(k.startswith('game/') for k in per_file)} files")
    # the lines that say of themselves that they are no role: not counted, shown apart so that the exemption is seen
    print(f"exempt by their own word (\"{NOT_A_ROLE}\"): {sum(k for _, _, k, _ in exempt)} places in {len(exempt)} lines")
    for name, n, k, line in exempt:
        print(f"  exempt {name}:{n}: {line[:140]}")
    record = read_record()
    built = {}
    if args.game:
        built = game(args.game)
        if args.list:
            for name, found in built.items():
                for n, k, line in found:
                    print(f"{name}:{n}: {k} {line[:150]}")
        for name, found in built.items():
            print(f"  {sum(k for _, k, _ in found):4d} {name}")
        print(f"army by number: the built game's maps\\script {total(built)} in {len(built)} files (the game's own lines too)")
    else:
        was = {k: v for k, v in record.items() if k.startswith("built/")}
        print(f"the built game's maps\\script (the game's own lines too): {sum(was.values())} in {len(was)} files as recorded - "
              f"counted again only with --game <built game>")
    if NARROW:
        return 0
    built_per_file = {name: sum(k for _, k, _ in found) for name, found in built.items()}
    if args.write:
        kept = built_per_file if args.game else {k: v for k, v in record.items() if k.startswith("built/")}
        with open(RECORD, "w", encoding="ascii", newline="\n") as f:
            f.write("# Places that tie a role to an army's number, per file (tools/test_army_numbers.py --write).\n")
            f.write("# A file may only go down: a new rule asks the roles' table (src/LocoFix/army_roles.h).\n")
            f.write("# built/...: the scripts of a built game, the game's own lines too (--game <built game> --write).\n")
            for name in sorted(per_file):
                f.write(f"{per_file[name]} {name}\n")
            for name in sorted(kept):
                f.write(f"{kept[name]} {name}\n")
        print(f"written: {os.path.relpath(RECORD, REPO)}")
        return 0
    failed = 0
    compared = dict(per_file)
    compared.update(built_per_file)
    for name in sorted(set(compared) | {k for k in record if args.game or not k.startswith("built/")}):
        now, was = compared.get(name, 0), record.get(name, 0)
        if now > was:
            failed += 1
            print(f"FAIL {name}: {now} places by an army's number, {was} recorded - ask the roles' table instead "
                  f"(--list shows the lines)")
        elif now < was:
            failed += 1
            print(f"FAIL {name}: {now} places, {was} recorded - write the record again (--write)")
    print("all passed" if not failed else "FAILED")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())