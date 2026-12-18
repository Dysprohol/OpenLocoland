r"""How many places still tie a role to an army's number (docs/dev/armies.md "No army by its number").

An army's number is its colour on the map; what it is in the level - a player's, the computer's, nobody's, whose
enemy - is the roles' table (src/LocoFix/army_roles.cpp). A line that compares an army with a number, or names an
army by a number where a role is meant, is a place that will not follow a map's table. This counts them, the same
way every time, so that the number can be followed down:

- LocoFix (src/LocoFix/*.cpp, *.h; not army_roles.cpp / .h, the table and its defaults): the code, and the script
  text the editor writes (the map's runner, in string literals);
- the scripts of the repository (game/maps/script: our files, and the lines our changes add to the game's);
- with --game <built game>: every script of maps\script as the game has it (the game's own lines too).

    python tools\test_army_numbers.py                  the repository's counts against tools\army_numbers.txt
    python tools\test_army_numbers.py --game build\x   the built game's scripts too (printed, not compared)
    python tools\test_army_numbers.py --list           every counted line
    python tools\test_army_numbers.py --write          tools\army_numbers.txt written from what is there now

The check fails when a file has more of them than tools\army_numbers.txt says (a new place by number), and asks for
the file to be written again when one has fewer, so the record never lags behind.

A line that names an army's number for another reason than a role - the shape of a record in the game's own map
files, say - carries the words "not a role:" and the reason in its comment, and is not counted.
"""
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

COMPARE = r"(?P<op>==|!=|<=|>=|<|>)\s*(?P<n>[0-3])\b"
BOUNDS = {("<", "0"), (">=", "0"), (">", "3"), ("<=", "3")}   # a check of the range, not of a role
# C++: an army compared with a number, the flags' army bits compared, the engine's own tests of them, "the other
# army" of two, a role's name standing for a number
CPP = [
    re.compile(r"\barmy\w*(?:\([^()]*\))?\s*\)*\s*" + COMPARE),
    re.compile(r">>\s*10\s*\)\s*&\s*3\s*\)*\s*" + COMPARE),
    re.compile(r"0x[cC]00\s*\)*\s*(?:==|!=)\s*(?:0x)?[0-9a-fA-F]+\b"),
    re.compile(r"\bcmp\s+e?[a-ds][xil],\s*0x(?:400|800|[cC]00)\b"),
    re.compile(r"\b1\s*-\s*\w*army\w*"),
    re.compile(r"\b(?:ARMY_(?:NEUTRALS?|PLAYER|ENEMY|PIRATES)|NEUTRALS?|PIRATES)\b"),
]
# The game's script language: an object's army compared with a number, an army's own variable compared with one,
# a function of an army called with a number, the per-army counts
SCRIPT = [
    re.compile(r"(?:ACT_GET_ARMY|act_getarmy)(?:\s*,\s*0\s*,\s*0)?\s*\)\s*\)*\s*" + COMPARE),
    re.compile(r"\b\w*army\w*(?:\[[^\]]*\])?\s*" + COMPARE),
    re.compile(r"\b(?:SetMoney|GetMoney|Flagman|SetFlagman|FirstTrain|NoArmyUnits|AddUnitLimit|GetStatistics|"
               r"SetCleverEnemyAttack|IsNoDepo)\(\s*[0-3]\s*[,)]"),
    re.compile(r"\bVID_COUNT[0-3]\b"),
]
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


def hits(text, patterns):
    k = 0
    for p in patterns:
        for m in p.finditer(text):
            groups = m.groupdict()
            if (groups.get("op"), groups.get("n")) not in BOUNDS:
                k += 1
    return k


def count_cpp(path):
    found = []
    for n, line in enumerate(open(path, encoding="utf-8", errors="replace").read().split("\n"), 1):
        if NOT_A_ROLE in line:
            continue
        code = code_of(line)
        strings = STRING.findall(code)
        k = hits(STRING.sub('""', code), CPP)
        for s in strings:   # the script text the editor writes
            k += hits(code_of(s.replace('\\"', '"')), SCRIPT)
        if k:
            found.append((n, k, line.strip()))
    return found


def count_script(lines):
    found = []
    for n, line in lines:
        if NOT_A_ROLE in line:
            continue
        k = hits(code_of(line), SCRIPT)
        if k:
            found.append((n, k, line.strip()))
    return found


def script_lines(path):
    text = open(path, encoding="latin-1").read().split("\n")
    if path.endswith(".patch"):   # the lines our change adds
        return [(n, line[1:]) for n, line in enumerate(text, 1) if line.startswith("+") and not line.startswith("+++")]
    return list(enumerate(text, 1))


def repository():
    counts = {}
    for name in sorted(os.listdir(LOCOFIX)):
        if name.endswith((".cpp", ".h")) and name not in BASE:
            counts["src/LocoFix/" + name] = count_cpp(os.path.join(LOCOFIX, name))
    for name in sorted(os.listdir(SCRIPTS)):
        if name.endswith((".lgc", ".patch")):
            counts["game/maps/script/" + name] = count_script(script_lines(os.path.join(SCRIPTS, name)))
    return {k: v for k, v in counts.items() if v}


def game(folder):
    counts = {}
    scripts = os.path.join(folder, "maps", "script")
    for name in sorted(os.listdir(scripts)):
        if name.endswith(".lgc"):
            found = count_script(script_lines(os.path.join(scripts, name)))
            if found:
                counts["maps/script/" + name] = found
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
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")   # the game's scripts hold text of other code pages
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    counts = repository()
    per_file = {name: sum(k for _, k, _ in found) for name, found in counts.items()}
    if args.list:
        for name, found in counts.items():
            for n, k, line in found:
                print(f"{name}:{n}: {line[:150]}")
    locofix = sum(v for k, v in per_file.items() if k.startswith("src/"))
    scripts = sum(v for k, v in per_file.items() if k.startswith("game/"))
    print(f"army by number: LocoFix {locofix} in {sum(k.startswith('src/') for k in per_file)} files, "
          f"the repository's scripts {scripts} in {sum(k.startswith('game/') for k in per_file)} files")
    if args.game:
        built = game(args.game)
        if args.list:
            for name, found in built.items():
                for n, k, line in found:
                    print(f"{name}:{n}: {line[:150]}")
        for name, found in built.items():
            print(f"  {sum(k for _, k, _ in found):4d} {name}")
        print(f"army by number: the built game's maps\\script {total(built)} in {len(built)} files")
    if args.write:
        with open(RECORD, "w", encoding="ascii", newline="\n") as f:
            f.write("# Places that tie a role to an army's number, per file (tools/test_army_numbers.py --write).\n")
            f.write("# A file may only go down: a new rule asks the roles' table (src/LocoFix/army_roles.h).\n")
            for name in sorted(per_file):
                f.write(f"{per_file[name]} {name}\n")
        print(f"written: {os.path.relpath(RECORD, REPO)}")
        return 0
    record = read_record()
    failed = 0
    for name in sorted(set(per_file) | set(record)):
        now, was = per_file.get(name, 0), record.get(name, 0)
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
