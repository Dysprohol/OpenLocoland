r"""Every test of tools\ is run by CI or left out with the reason, so a test added there is not forgotten: a
tools\test_*.py is named on a `run:` line of .github/workflows/ci.yml; a compiled tools\test_*.cpp is named on one, or
driven by a tools\*.py (a .py of its name, or its file name inside one); else it is in LEFT_OUT below with the reason
it cannot run there and what runs it instead.

    python tools\test_ci_lists.py

Exits with 1 when a test is in none of them, or LEFT_OUT names one that is not there.
"""
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(REPO, "tools")
LEFT_OUT = {
    "test_mods.py": "needs a built game's objects.res (tools\\build.py --target with the captured game files); run by hand",
    "test_script_value.py": "needs the game's Steam.exe; run by hand (docs/dev/working.md)",
    "test_setup_language.py": "needs the editions' game files (tools\\editions.py's store); run by hand",
    "test_mod_icons.cpp": "a hand tool on a game folder with mods: writes the icons' atlases to look at",
    "test_vid_shadow.cpp": "a hand tool on the game's own pictures (vid\\*.vid); run by hand",
}

ci = open(os.path.join(REPO, ".github", "workflows", "ci.yml"), encoding="utf-8").read()
runs = "\n".join(m.group(1) for m in re.finditer(r"^\s*(?:- )?run:\s*(.+)$", ci, re.M))   # the run: lines only
drivers = "\n".join(open(os.path.join(TOOLS, f), encoding="utf-8", errors="replace").read()
                    for f in os.listdir(TOOLS) if f.endswith(".py") and f != "test_ci_lists.py")
names = sorted(f for f in os.listdir(TOOLS) if f.startswith("test_") and f.endswith((".py", ".cpp")))
bad, counts = [], {".py": [0, 0, 0], ".cpp": [0, 0, 0]}   # run by CI (a .cpp: or driven by a .py test), left out, in neither
for f in names:
    kind = os.path.splitext(f)[1]
    run = f"tools/{f}" in runs or (kind == ".cpp" and (os.path.isfile(os.path.join(TOOLS, f[:-4] + ".py")) or f in drivers))
    i = 0 if run else 1 if f in LEFT_OUT else 2
    counts[kind][i] += 1
    if i == 2:
        bad.append(f"{f}: run by no run: line of ci.yml{' nor driven by a tools .py' if kind == '.cpp' else ''}, and not in "
                   "LEFT_OUT of tools/test_ci_lists.py")
bad += [f"{f}: in LEFT_OUT, but tools/{f} is not there" for f in LEFT_OUT if f not in names]
print("\n".join(bad + [f"{sum(c)} tests{k}: {c[0]} run by CI{' or driven by a .py test' if k == '.cpp' else ''}, {c[1]} left out with a reason, {c[2]} in neither"
                       for k, c in counts.items()]))
sys.exit(1 if bad else 0)
