r"""The map editor's template that LocoFix puts back (src/LocoFix/template_restore.cpp, docs/dev/changes.md 669) is
the one Setup installs: every file of tools/build_locofix.py's TEMPLATE_FILES is in game/maps.new/template/ and
copied by tools/build.py as it is (not packed into the .map), template_files.h made from them gives the same bytes,
the files the editor's new map reads (editor_newmap.cpp) are all among them, and template.map - its ground and rails
mission 1's, made from the player's game - is not. With a game folder built by tools/build.py, its maps\template\
files are compared too.

    python tools\test_template_restore.py [<game folder>]
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import build  # noqa: E402
import build_locofix  # noqa: E402

bad = []
names = build_locofix.TEMPLATE_FILES
folder = build_locofix.TEMPLATE_DIR
if "template.map" in names or any(n.lower().endswith((".map", ".vid")) for n in names):
    bad.append("TEMPLATE_FILES names a map or a picture - those are made from the player's game, never compiled in")
for n in names:
    if not os.path.isfile(os.path.join(folder, n)):
        bad.append(f"game/maps.new/template/{n} is not there")
    elif n.lower() in build.MAP_MODEL or n.lower() == build.BASE_MAP or build.player_data(os.path.join("maps", n)):
        bad.append(f"{n}: build.py does not copy it as it is")
if "template" not in build.HIDDEN_MAPS:
    bad.append("build.py no longer hides maps\\template")

# the header read back: the same bytes, the same names, in the same order
header = build_locofix.template_header()
arrays = {int(i): bytes(int(b) for b in body.replace("\n", "").split(","))
          for i, body in re.findall(r"template_file_(\d+)\[\] = \{(.*?)\};", header, re.S)}
entries = re.findall(r'\{"([^"]+)", template_file_(\d+), (\d+)\}', header)
if [e[0] for e in entries] != list(names):
    bad.append(f"template_files.h names {[e[0] for e in entries]}, not {list(names)}")
for name, i, size in entries:
    data = open(os.path.join(folder, name), "rb").read()
    if arrays.get(int(i)) != data or int(size) != len(data):
        bad.append(f"template_files.h: {name} is not the file's bytes")

# what the editor reads from the template (editor_newmap.cpp)
newmap = open(os.path.join(REPO, "src", "LocoFix", "editor_newmap.cpp"), encoding="utf-8").read()
read = set(re.findall(r'TEMPLATE_FOLDER\) \+ "([^"]+)"', newmap))
m = re.search(r'for \(const char\* text : \{([^}]*)\}\)\s*\n\s*write_file\([^\n]*TEMPLATE_FOLDER', newmap)
read |= set(re.findall(r'"([^"]+)"', m.group(1))) if m else set()
if not m or "template.lgc" not in read:
    bad.append("editor_newmap.cpp: the template's files it reads were not found - update this test")
for n in sorted(read - set(names)):
    bad.append(f"editor_newmap.cpp reads maps\\template\\{n}, which is not in TEMPLATE_FILES")
if newmap.count("template_read(") < 2:
    bad.append("editor_newmap.cpp reads the template without template_read (no copy when the file is gone)")

# a built game folder's template
if len(sys.argv) > 1:
    for n in names:
        path = os.path.join(sys.argv[1], "maps", "template", n)
        if not os.path.isfile(path) or open(path, "rb").read() != open(os.path.join(folder, n), "rb").read():
            bad.append(f"{path}: not the repository's file")

print("\n".join(bad) if bad else f"OK: {len(names)} files of the template, as Setup installs them; the editor reads "
      f"{len(read)} of them")
sys.exit(1 if bad else 0)
