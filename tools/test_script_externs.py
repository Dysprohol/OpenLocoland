r"""Test of the script functions LocoFix adds: none may take a number the engine implements or another of ours.

    python tools\test_script_externs.py [<repository>]
    python tools\test_script_externs.py --self-test

A script calls an engine function by its number (`extern Name(...) N;`, maps\script\export.lgc), and LocoFix's
hook of Script_CallExtern (src/LocoFix/restart.cpp) answers the numbers of its own functions before the engine
sees them. A number the engine already implements is then taken from every script that calls the engine's
function: BriefingPages took 212, the engine's TrainProperty, from v0.2.14-beta.3 to beta.4, and the enemy's
trains of the missions read every train's speed, health and ammunition as 0 (issue 27). A number another of
LocoFix's functions answers is the same trap one step on: the first handler in restart.cpp takes every call (the
triggers' TriggerFire was planned as 219, the menu's LanMap, and every call of it was refused as the menu's).

The engine's numbers are the 122 cases of Script_CallExtern in re/symbols.csv (`<address>;c;<n> <Name>;...`).
Checked:
  - every `extern Name(...) N;` of our scripts - game\**\*.lgc, the added lines of game\**\*.patch, and the scripts
    LocoFix writes itself (the declarations in the string literals of src\LocoFix: the editor's blocks) - has a
    number the engine does not implement, and no number has two names;
  - every hook constant of src\LocoFix (`EXTERN_... = N`, and lan.cpp's `EX_... = N`) that the engine implements is
    one script_safety.cpp guards on purpose (Exec, the files, the registry: the engine's own function, refused or let
    through) or car_roles.cpp answers for one value the engine has not (GetVidData's VID_ROLE; every other call goes on
    to the engine), and no two constants of different files answer one number (the guards' files left out: they name the
    numbers they guard).
--self-test plants the old plan's TriggerFire 219 (a declaration in a written script and its hook constant) into what
was read and expects both checks to fail. Needs only the repository. Exits with 1 when a check fails.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GUARDED = ("script_safety.cpp", "script_orders.cpp", "car_roles.cpp")   # wrap the engine's own functions on purpose
DECLARATION = r"extern\s+(\w+)\s*\([^)]*\)\s*(\d+)\s*;"


def engine_numbers(repo):
    numbers = {}
    with open(os.path.join(repo, "re", "symbols.csv"), encoding="utf-8") as f:
        for line in f:
            parts = line.rstrip("\n").split(";")
            if len(parts) >= 3 and parts[1] == "c":
                m = re.fullmatch(r"(\d+) (\w+)", parts[2])
                if m:
                    numbers[int(m.group(1))] = m.group(2)
    return numbers


def script_declarations(repo):
    found = []   # (number, name, file)
    pattern = re.compile(r"^\s*" + DECLARATION)
    files = glob.glob(os.path.join(repo, "game", "**", "*.lgc"), recursive=True)
    files += glob.glob(os.path.join(repo, "game", "**", "*.patch"), recursive=True)
    for path in files:
        with open(path, encoding="latin-1") as f:
            for line in f:
                if path.endswith(".patch"):
                    if not line.startswith("+") or line.startswith("+++"):
                        continue
                    line = line[1:]
                m = pattern.match(line)
                if m:
                    found.append((int(m.group(2)), m.group(1), os.path.relpath(path, repo)))
    # the scripts LocoFix writes: a declaration at the start of a string literal ("extern Name(int t) N;   // ...")
    written = re.compile(r'"\s*' + DECLARATION)
    for path in glob.glob(os.path.join(repo, "src", "LocoFix", "*.cpp")):
        with open(path, encoding="utf-8", errors="replace") as f:
            for line in f:
                for m in written.finditer(line):
                    found.append((int(m.group(2)), m.group(1), os.path.relpath(path, repo)))
    return found


def hook_constants(repo):
    found = []   # (number, constant, file)
    for path in glob.glob(os.path.join(repo, "src", "LocoFix", "*.cpp")):
        with open(path, encoding="utf-8", errors="replace") as f:
            text = f.read()
        for m in re.finditer(r"\b(EXTERN_\w+|EX_\w+)\s*=\s*(\d+)\b", text):
            found.append((int(m.group(2)), m.group(1), os.path.basename(path)))
    return found


def check(engine, declarations, constants):
    failed = []
    if len(engine) < 100:
        failed.append(f"re/symbols.csv: only {len(engine)} cases of Script_CallExtern read")
    names = {}
    for number, name, path in declarations:
        if number in engine:
            failed.append(f"{path}: extern {name} {number} - the engine's {engine[number]}")
        if names.setdefault(number, name) != name:
            failed.append(f"{path}: extern {name} {number} - also {names[number]}")
    owners = {}
    for number, constant, path in constants:
        if number in engine and path not in GUARDED:
            failed.append(f"src/LocoFix/{path}: {constant} = {number} - the engine's {engine[number]}")
        if number in engine or path in GUARDED:
            continue   # a guard (script_safety.cpp: the menu's own functions only from maps\menu.map) sits beside its answer
        other = owners.setdefault(number, (constant, path))
        if other[1] != path:
            failed.append(f"src/LocoFix/{path}: {constant} = {number} - also {other[0]} of {other[1]}")
    return failed


def main(argv):
    if argv[1:2] == ["--self-test"]:
        repo = os.path.dirname(HERE)
        engine = engine_numbers(repo)
        declarations = script_declarations(repo) + [(219, "TriggerFire", "src/LocoFix/editor_mission.cpp (planted)")]
        constants = hook_constants(repo) + [(219, "EXTERN_TRIGGER_FIRE", "trigger_mark.cpp (planted)")]
        failed = check(engine, declarations, constants)
        caught = [line for line in failed if "219" in line]
        ok = any("also LanMap" in line or "TriggerFire 219 - also" in line for line in caught) and \
            any("EXTERN_TRIGGER_FIRE = 219" in line or "also EXTERN_TRIGGER_FIRE" in line for line in caught)
        for line in caught:
            print("caught:", line)
        print("self-test: the old plan's 219 " + ("is caught twice (declaration and constant)" if ok else "is NOT caught"))
        return 0 if ok else 1
    repo = os.path.abspath(argv[1]) if len(argv) > 1 else os.path.dirname(HERE)
    engine = engine_numbers(repo)
    declarations = script_declarations(repo)
    constants = hook_constants(repo)
    failed = check(engine, declarations, constants)
    for line in failed:
        print("FAIL", line)
    print(f"{len(engine)} engine functions, {len(declarations)} extern declarations of ours, "
          f"{len(constants)} hook constants: {'FAILED' if failed else 'all free'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
