r"""Test that every option a player sets stays that player's own: view, sound or input, never the network match's.

    python tools\test_player_options.py [--list]

Each player of a match keeps their own settings - the mouse buttons, the interface's size, the sound, the minimap,
the shadows, the cores, the resolution and the rest (docs/dev/lockstep-design.md "Every player's own options") -,
and a setting may only change what that player sees, hears or how their input is read, never the simulation, the
step's hash or a message of the match. This finds the options by itself, so that a new one is not forgotten:

- the names the settings pages write (`SetReg(..., "<name>", ...)` of our scripts: the main menu's page, the Esc
  menu's OPTIONS page, optfields.lgc - and of the game's own scripts' patches);
- the registry and ini names LocoFix reads or writes (a string on a line with RegQueryValueEx, RegGetValue,
  RegSetValueEx, reg_number, a REG_ constant, read_option, read_chosen, test_value or the launcher's options table).

Every place in src\LocoFix that names such an option must be in READERS with what it does with it; a new option, or
an old one read in a new place, fails until someone says there (and checks) that it ends in the view, the sound,
the input, the launcher, the editor or a problem report - or is made the same on both machines (compared at the
handshake, or set aside in a match). The scripts' side of the same rule is tools\test_script_view_vars.py: the
simulation's scripts may not read an option (GetReg and the other externs of this machine's state) without a
reviewed reason there. Exit code 1 when a place is not reviewed. --list prints every option and where it is named.
"""
import argparse
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
SRC = os.path.join(REPO, "src", "LocoFix")

OPTION_LINE = re.compile(r"Reg(Set|Query)ValueEx|RegGetValue|reg_number\(|\bREG_\w+\s*\[?\]?\s*=|read_option\(|read_chosen\(|test_value\(|"
                         r"\{\"[A-Z]\w+\", \"maps\\\\")
LITERAL = re.compile(r'"([A-Za-z_][A-Za-z0-9_]{2,40})"')
NOT_NAMES = {"SOFTWARE", "Software", "RegCreateKeyExA", "RegGetValueA", "RegOpenKeyExA",   # function names looked up
             # mods_key.cpp's imports hooked to note a setting read while the mods' pictures are made (none is read)
             "RegGetValueW", "RegQueryValueExA", "RegQueryValueExW"}
# The original game's own settings (its Esc menu's page, in the Steam scripts, not in this repository): the volumes and
# the mouse buttons.
ORIGINAL = {"sound": "the original's settings page", "music": "the original's settings page",
            "mouse_swap": "the original's settings page"}

# Kinds: view (what this player sees), sound, input (how this player's keys and buttons are read - the commands made
# from them are the same), launcher (the start window, before any level), editor (the map editor, never in a match),
# report (a problem report's text), compared (the handshake makes it the same on both or refuses the match),
# match-off (a match sets it aside), store (written or carried, not acted on).
READERS = {
    "minimap.cpp": {"MinimapSize": "view: the minimap's size on this screen"},
    "interface_scale.cpp": {"InterfaceScale": "view: the interface's pictures and the state bar's tiles - interface "
                                              "objects, outside the hash, their random draws the drawing's own",
                            "EditorInterfaceScale": "editor: the editor's interface"},
    "shadow_stencil.cpp": {"MergedShadows": "view: how overlapping shadows are drawn"},
    "side_flash.cpp": {"Flashes": "view: how bright the screen's flashes are drawn - the effect's start, length and "
                                  "the script's call stay the same"},
    "thread_pool.cpp": {"Cores": "editor: the worker pool's threads; its only users are the map editor's ground "
                                 "loops (editor_ground.cpp), never a match - and their parts give the same bytes "
                                 "for any count"},
    "sound_volumes.cpp": {"sound": "sound: the effects' volume", "music": "sound: the music's volume"},
    "frame_limit.cpp": {"FrameLimit": "view: the frames' pace - a match's frame is 16 ms whatever it says "
                                      "(lockstep-design.md section 5)",
                        "FpsCounter": "view: the counter on the picture"},
    "resolutions.cpp": {"ScreenX": "launcher: the window's size (the view; the drawing's random numbers are its own)",
                        "ScreenY": "launcher: the window's size"},
    "draw_gateway.cpp": {"DrawLayer": "launcher: the drawing layer - a match of two layers stays the same (mp-test)",
                         "GraphicsApi": "launcher: the drawing layer's interface"},
    "language.cpp": {"Language": "compared: the pack's texts are shown only; its scripts' logic is compared at the "
                                 "handshake (lockstep-design.md section 3, Languages)"},
    "mods.cpp": {"Mods": "compared: mods in use are compared at the handshake, a difference refuses the match"},
    "options.cpp": {"Cheats": "match-off: a match's scripts always get the off file",
                    "UnlockMissions": "match-off: the main menu's; a match's scripts always get the off file"},
    "zoom.cpp": {"ZoomGlide": "view: the zoom's glide (a test's value)", "ZoomMaxPixels": "view: the zoom's limit (a test's value)"},
    "zoom_view.cpp": {"ZoomFilter": "view: the zoomed picture's filter (a test's value)"},
    "update_check.cpp": {"UpdateAsked": "launcher", "UpdateAutoDownload": "launcher", "UpdateCheckAtStart": "launcher",
                         "UpdateLastCheck": "launcher", "UpdatePrereleases": "launcher"},
    "editor_edit.cpp": {"EditorHints": "editor", "EditorMusic": "editor", "EditorMusicFile": "editor",
                        "EditorScatter": "editor", "EditorWheelSwap": "editor", "music": "editor: its own music's volume"},
    "editor_mission.cpp": {"music": "editor: the mission settings' music"},
    "profile.cpp": {"EditorProfile": "editor"},
    "draw_census.cpp": {"DrawCalls": "view: a count of the drawing's calls (tests)"},
    "car_guard.cpp": {"CarRepair": "match-off: read only in test mode (LOCOFIX_TEST=1, the tests' switch of the load's "
                                    "repair) - a player's game and a match never read it, the repair is always on"},
    "report.cpp": dict.fromkeys(["DrawLayer", "EditorInterfaceScale", "GraphicsApi", "InterfaceScale", "Language",
                                 "MinimapSize", "ScreenX", "ScreenY"], "report: written into a problem report's summary"),
    "restart.cpp": {"return": "store: the editor's way back from a played map, never in a match"},
}

def script_names():
    """{name: where} of the settings pages' SetReg."""
    found = {}
    paths = glob.glob(os.path.join(REPO, "game", "**", "*.lgc"), recursive=True) + \
        glob.glob(os.path.join(REPO, "game", "**", "*.patch"), recursive=True)
    for path in sorted(paths):
        text = open(path, encoding="latin-1").read()
        if path.endswith(".patch"):
            text = "\n".join(l[1:] for l in text.splitlines() if l.startswith("+") and not l.startswith("+++"))
        for m in re.finditer(r'SetReg\(\s*"[^"]*"\s*,\s*"([A-Za-z_]\w*)"', text):
            found.setdefault(m.group(1), os.path.relpath(path, REPO))
    return found


def locofix_names():
    """{name: where} of the registry and ini names LocoFix reads or writes."""
    found = {}
    for path in sorted(glob.glob(os.path.join(SRC, "*.cpp"))):
        for line in open(path, encoding="utf-8", errors="replace"):
            code = line.split("//")[0]
            if OPTION_LINE.search(code):
                for n in LITERAL.findall(code):
                    if n not in NOT_NAMES:
                        found.setdefault(n, os.path.basename(path))
    return found


def places(names):
    """{(file, name)} of every .cpp that names an option as a string."""
    out = set()
    for path in sorted(glob.glob(os.path.join(SRC, "*.cpp"))):
        text = open(path, encoding="utf-8", errors="replace").read()
        for n in names:
            if '"' + n + '"' in text:
                out.add((os.path.basename(path), n))
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--list", action="store_true")
    a = p.parse_args()
    names = dict(ORIGINAL)
    names.update(locofix_names())
    names.update(script_names())
    found = places(names)
    if a.list:
        for n in sorted(names):
            print(n, names[n], " ".join(sorted(f for f, m in found if m == n)))
    failed = []
    for f, n in sorted(found):
        if n not in READERS.get(f, {}):
            failed.append(f"src\\LocoFix\\{f} names the option {n} ({names[n]}) - say in READERS what it does with it "
                          "(view, sound, input, launcher, editor, report, compared, match-off, store) after checking that "
                          "it never reaches the simulation, the hash or a message of the match")
    for f, kinds in sorted(READERS.items()):
        for n in kinds:
            if (f, n) not in found:
                failed.append(f"READERS has {f} {n}, which is no longer named there - take it out")
    for line in failed:
        print("FAIL", line)
    print(f"{len(names)} options, {len(found)} places in LocoFix: {'FAILED' if failed else 'all reviewed'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
