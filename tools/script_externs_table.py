r"""The table of the script functions a script may declare: their numbers and parameter counts.

    python tools\script_externs_table.py [--check] [<folder of scripts> ...]

A script calls a function of the game by `extern Name(params) N;`: the compiler writes N as one byte of bytecode, the
interpreter's opcode, and at the call pushes as many values as the declaration has parameters; the function then takes
as many as it was written to take. A number under 65 is one of the interpreter's own opcodes (a variable's access, a
jump, a return), one over 255 is cut to its low byte, and a count lower than the function's makes it take values that
are not its arguments - the frame of the call, below it (the interpreter's "'pop, but not push' stack error").
script_safety.cpp refuses at compile a call of a function that is not in this table with that count.

Its sources, all in this repository:
  - the engine's functions: the cases of Script_CallExtern in re/symbols.csv (`<address>;c;<n> <Name>;<Name>(<params>)
    - ...`), their parameters as the engine's own export.lgc declares them;
  - LocoFix's own: every `extern Name(...) N;` of game\**\*.lgc and the added lines of game\**\*.patch, and of the scripts
    LocoFix writes itself (its sources' strings and comments, src\LocoFix; ModScriptsStarted 229 made up at run time);
  - the numbers the game's export.lgc declares that the engine never implemented: ReCalcGridZ 81 (LocoFix answers it,
    ground.cpp), the network game's Send / Receive / SetNet 193-195 (LocoFix answers those numbers as ArmyRole /
    PlayerArmy / SaluteArmy, army_roles.cpp, and takes what they take), GetNetKey / GetNetInputState 196-197 and
    PatrolEngineToPoints 248 (nobody answers: the call does nothing and takes nothing), GetNetInfo 192, GetStatistics
    210, CalcStatistics 211 (LocoFix's menu functions answer those numbers and take fewer: the values left over are
    dropped at the statement's end) - every map includes export.lgc.
Writes src/LocoFix/script_externs_table.h; --check only compares (exit 1 when it differs). With folders of scripts
(the game's own, players' maps) it also lists every declaration in them the table would refuse.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT = os.path.join(REPO, "src", "LocoFix", "script_externs_table.h")
EXPORT_ONLY = {81: ("ReCalcGridZ", 1), 192: ("GetNetInfo", 1), 193: ("Send", 1), 194: ("Receive", 0), 195: ("SetNet", 1),
               196: ("GetNetKey", 1), 197: ("GetNetInputState", 1), 210: ("GetStatistics", 2), 211: ("CalcStatistics", 5),
               248: ("PatrolEngineToPoints", 5)}
GENERATED = {229: ("ModScriptsStarted", 0)}   # mod_scripts.h: "extern ModScriptsStarted() " + its number
# of the numbers above, those nobody answers: the call does nothing and takes no value (Script_CallExtern's default).
# 193-195 are not among them: LocoFix answers them (army_roles.cpp: ArmyRole 2, PlayerArmy 1, SaluteArmy 1, each
# gives a value), so their count is what LocoFix's declarations say (game\maps\script\armies.lgc).
UNANSWERED = {196, 197, 248}
DECL = re.compile(r"(?m)^[ \t]*extern\s+(\w+)\s*\(([^)]*)\)\s*(-?\w+)\s*;")


def count_of(params):
    params = params.strip()
    return 0 if not params or params == "void" else len(params.split(","))


def engine():
    found = {}
    with open(os.path.join(REPO, "re", "symbols.csv"), encoding="utf-8") as f:
        for line in f:
            parts = line.rstrip("\n").split(";")
            if len(parts) >= 4 and parts[1] == "c":
                m = re.fullmatch(r"(\d+) (\w+)", parts[2])
                s = re.match(r"\s*\w+\s*\(([^)]*)\)", parts[3])
                if m and s:
                    found[int(m.group(1))] = (m.group(2), count_of(s.group(1)))
    return found


def text_of(path):
    t = open(path, "rb").read().decode("cp1251", "replace")
    if path.endswith(".patch"):
        t = "\n".join(l[1:] for l in t.split("\n") if l.startswith("+") and not l.startswith("+++"))
    t = re.sub(r"/\*.*?\*/", " ", t, flags=re.S)
    return re.sub(r"//[^\n]*", "", t)


def declarations(paths):
    for path in paths:
        for m in DECL.finditer(text_of(path)):
            try:
                number = int(m.group(3), 0)
            except ValueError:
                number = None
            yield number, m.group(1), count_of(m.group(2)), path


def pops_of(t):
    """number -> how many values its function takes off the stack: the engine's own count, else LocoFix's (its
    declaration that is not export.lgc's alone - LanReport 0, EditorBriefing 1, CustomMapTitle 1, ReCalcGridZ 1), 0 for
    the numbers nobody answers."""
    e = engine()
    out = {}
    for n, counts in t.items():
        if n in e:
            out[n] = e[n][1]
        elif n in UNANSWERED:
            out[n] = 0
        else:
            own = [c for c, name in counts.items() if not (n in EXPORT_ONLY and EXPORT_ONLY[n] == (name, c))]
            out[n] = own[0] if len(own) == 1 else EXPORT_ONLY[n][1] if n in EXPORT_ONLY and not own else None
            if out[n] is None:
                raise SystemExit("extern %d: no single count its function takes (%s)" % (n, counts))
    return out


def table():
    t = {}   # number -> {count: name}
    for n, (name, c) in engine().items():
        t.setdefault(n, {})[c] = name
    ours = glob.glob(os.path.join(REPO, "game", "**", "*.lgc"), recursive=True)
    ours += glob.glob(os.path.join(REPO, "game", "**", "*.patch"), recursive=True)
    for n, name, c, _ in declarations(ours):
        if n is not None and 65 <= n <= 254:
            t.setdefault(n, {}).setdefault(c, name)
    # the scripts LocoFix writes itself (the editor's runner, the mods' level text, ...): their declarations in its
    # sources' strings and comments, and the one made up at run time
    anywhere = re.compile(r"extern\s+(\w+)\s*\(([^)]*)\)\s*(\d+)\s*;")
    for path in glob.glob(os.path.join(REPO, "src", "LocoFix", "*.cpp")) + glob.glob(os.path.join(REPO, "src", "LocoFix", "*.h")):
        for m in anywhere.finditer(open(path, encoding="utf-8", errors="replace").read()):
            n = int(m.group(3))
            if 65 <= n <= 254:
                t.setdefault(n, {}).setdefault(count_of(m.group(2)), m.group(1))
    for n, (name, c) in list(EXPORT_ONLY.items()) + list(GENERATED.items()):
        t.setdefault(n, {}).setdefault(c, name)
    return t


def header(t):
    lines = ["// Generated by tools/script_externs_table.py from re/symbols.csv and game\\ - do not edit by hand.",
             "// The script functions a script may call: number, the parameter counts declared for it (a bit each), how",
             "// many values its function takes off the stack.",
             "#pragma once", "", "#include <cstdint>", "", "namespace script_externs {", "",
             "struct Extern { uint8_t number; uint32_t counts; uint8_t pops; const char* names; };", "",
             "constexpr Extern TABLE[] = {"]
    pops = pops_of(t)
    for n in sorted(t):
        mask = 0
        for c in t[n]:
            mask |= 1 << c
        names = ", ".join("%s(%d)" % (name, c) for c, name in sorted(t[n].items()))
        lines.append('    {%d, 0x%x, %d, "%s"},' % (n, mask, pops[n], names))
    lines += ["};", "", "// Whether a call of function `number` with `count` parameters is one the game has.",
              "inline bool known(long long number, long long count) {",
              "    if (number < 65 || number > 254 || count < 0 || count > 31) return false;",
              "    for (const Extern& e : TABLE)",
              "        if (e.number == number) return (e.counts >> count) & 1;",
              "    return false;", "}", "",
              "// How many values function `number` takes off the stack, -1 for a number not in the table.",
              "inline int pops(long long number) {",
              "    for (const Extern& e : TABLE)",
              "        if (e.number == number) return e.pops;",
              "    return -1;", "}", "",
              "// The interpreter's check before a call (script_bounds.cpp): how many of the values the function takes are",
              "// not above the caller's frame (`above` there) - copies of those under it are put in their place.",
              "inline int missing(long long number, int above) {",
              "    const int p = pops(number);",
              "    return p > above ? p - above : 0;", "}", "",
              "// The check after a call (script_safety.cpp): the value stack went from `before` to `after` as the table says -",
              "// its count taken, 0 or 1 given. A number not in the table is not judged.",
              "inline bool stack_change_ok(long long number, int before, int after) {",
              "    const int p = pops(number);",
              "    if (p < 0) return true;",
              "    const int gave = after - before + p;",
              "    return gave == 0 || gave == 1;", "}", "",
              "}  // namespace script_externs", ""]
    return "\n".join(lines)


def main():
    check = "--check" in sys.argv
    folders = [a for a in sys.argv[1:] if a != "--check"]
    t = table()
    text = header(t)
    old = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
    if check:
        if old != text:
            print("src/LocoFix/script_externs_table.h is not the table of re/symbols.csv and game\\ - run tools/script_externs_table.py")
            return 1
    elif old != text:
        with open(OUT, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("written", os.path.relpath(OUT, REPO))
    print("%d functions in the table" % len(t))
    refused = 0
    for folder in folders:
        paths = [p for ext in ("lgc", "patch") for p in glob.glob(os.path.join(folder, "**", "*." + ext), recursive=True)]
        for n, name, c, path in declarations(paths):
            ok = n is not None and n in t and c in t[n]
            if not ok:
                refused += 1
                print("REFUSED %s(%d) %s - %s" % (name, c, n, os.path.relpath(path, folder)))
    if folders:
        print("%d declarations the table refuses" % refused)
    return 0


if __name__ == "__main__":
    sys.exit(main())
