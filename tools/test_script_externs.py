r"""Test of the script functions LocoFix adds: none may take a number the engine implements.

    python tools\test_script_externs.py

A script calls an engine function by its number (`extern Name(...) N;`, maps\script\export.lgc), and LocoFix's
hook of Script_CallExtern (src/LocoFix/restart.cpp) answers the numbers of its own functions before the engine
sees them. A number the engine already implements is then taken from every script that calls the engine's
function: BriefingPages took 212, the engine's TrainProperty, from v0.2.14-beta.3 to beta.4, and the enemy's
trains of the missions read every train's speed, health and ammunition as 0 (issue 27).

The engine's numbers are the 122 cases of Script_CallExtern in re/symbols.csv (`<address>;c;<n> <Name>;...`).
Checked:
  - every `extern Name(...) N;` of our scripts (game\**\*.lgc and the added lines of game\**\*.patch) has a number
    the engine does not implement, and no number has two names;
  - every `EXTERN_... = N` of src\LocoFix that the engine implements is one script_safety.cpp guards on purpose
    (Exec, the files, the registry: the engine's own function, refused or let through).
Needs only the repository (this one, or the folder given - an older checkout). Exits with 1 when a check fails.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.dirname(HERE)
GUARDED = ("script_safety.cpp", "script_orders.cpp")   # wrap the engine's own functions on purpose


def engine_numbers():
    numbers = {}
    with open(os.path.join(REPO, "re", "symbols.csv"), encoding="utf-8") as f:
        for line in f:
            parts = line.rstrip("\n").split(";")
            if len(parts) >= 3 and parts[1] == "c":
                m = re.fullmatch(r"(\d+) (\w+)", parts[2])
                if m:
                    numbers[int(m.group(1))] = m.group(2)
    return numbers


def script_declarations():
    found = []   # (number, name, file)
    pattern = re.compile(r"^\s*extern\s+(\w+)\s*\([^)]*\)\s*(\d+)\s*;")
    files = glob.glob(os.path.join(REPO, "game", "**", "*.lgc"), recursive=True)
    files += glob.glob(os.path.join(REPO, "game", "**", "*.patch"), recursive=True)
    for path in files:
        with open(path, encoding="latin-1") as f:
            for line in f:
                if path.endswith(".patch"):
                    if not line.startswith("+") or line.startswith("+++"):
                        continue
                    line = line[1:]
                m = pattern.match(line)
                if m:
                    found.append((int(m.group(2)), m.group(1), os.path.relpath(path, REPO)))
    return found


def hook_constants():
    found = []   # (number, constant, file)
    for path in glob.glob(os.path.join(REPO, "src", "LocoFix", "*.cpp")):
        with open(path, encoding="utf-8", errors="replace") as f:
            text = f.read()
        for m in re.finditer(r"\b(EXTERN_\w+)\s*=\s*(\d+)\b", text):
            found.append((int(m.group(2)), m.group(1), os.path.basename(path)))
    return found


def main():
    engine = engine_numbers()
    failed = []
    if len(engine) < 100:
        failed.append(f"re/symbols.csv: only {len(engine)} cases of Script_CallExtern read")
    names = {}
    declarations = script_declarations()
    for number, name, path in declarations:
        if number in engine:
            failed.append(f"{path}: extern {name} {number} - the engine's {engine[number]}")
        if names.setdefault(number, name) != name:
            failed.append(f"{path}: extern {name} {number} - also {names[number]}")
    constants = hook_constants()
    for number, constant, path in constants:
        if number in engine and path not in GUARDED:
            failed.append(f"src/LocoFix/{path}: {constant} = {number} - the engine's {engine[number]}")
    for line in failed:
        print("FAIL", line)
    print(f"{len(engine)} engine functions, {len(declarations)} extern declarations of ours, "
          f"{len(constants)} hook constants: {'FAILED' if failed else 'all free'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
