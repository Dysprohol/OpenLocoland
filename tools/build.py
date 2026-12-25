r"""Assembles the ready game from the Steam original and the repo contents.

    python tools\build.py [--target <folder>] [--steam <game folder in Steam>]
                          [--locofix <LocoFix.dll>] [--captured <folder>] [--dev] [--no-clean]
                          [--skip-verify] [--language <code>]

The default target is the folder Locoland next to the repository (..\Locoland).
--locofix takes a prebuilt LocoFix.dll instead of compiling src\LocoFix (the installer,
tools/release.py), --captured keeps the language captures in another folder than captured/,
--dev copies the developer helpers of game/ too (run_map.cmd, edit_map.cmd), which a build
without it leaves out and removes from the target, --no-clean removes nothing (clean_up),
--skip-verify goes on with a Steam.exe of another version and with Steam files our changes
cannot be placed in (below), --language names the game's language (Setup's choice): the note of
mods\textures (OWN_README) is written in it, in English without it.

The Steam copy has to be the original: Steam.exe must be the Steam version of 2003-10-07 (its
SHA-256, the exe LocoFix is made for) - a changed or replaced exe stops the build with a request
to verify the game files in Steam. The files our patches change (scripts and menus:
game/**/*.patch and the scripts of lang/<code>/) are checked before anything is built: one with
the SHA-256 of the Polish and English depots (ORIGINAL_SHA256) is fine; another one - a player
changed it - is fine when every patch that targets it
can be placed (patch_text.apply_patch places a change by its lines; logged once per file), and
stops the build naming the file and the change that cannot be placed otherwise. With
--skip-verify (Setup's "Skip verification of the game files - install as it is") such a file is left as the player's, with a
warning naming what of ours it would carry (FEATURES), and the build goes on; a Steam.exe of
another version is installed as it is, with none of our changes (build_as_is, AS_IS). One edit players
made is undone first: a `#define KEYS_ENABLE` line added to maps\script\constants.lgc to turn on
the developer keys (the launcher's Cheats option now). Then an edition's own version of a script
becomes the one every other edition has (EDITION_FIXES: the Russian depot's six scripts of an
earlier build), so two clean copies of one version agree in every file a network match compares,
and our patches are placed in that one file. Only the
game's own files and folders of the Steam folder's root are used: anything else there (a
DirectDraw wrapper such as dgVoodoo2, DDrawCompat or cnc-ddraw, DxWnd, config files) is ignored
and listed, and such a file copied into the target by an older build is removed.

Order:
  1. game files from Steam (without Steam.exe, steam.cfg and the movies in video/ - the
     intros are off, game/maps/logo.lgc.patch); the
     language files (languages.LANGUAGE_FILES) are taken from the English capture
     (captured/en/) instead of the language Steam has installed, so the root of the game -
     the fallback of every pack - is English (with no English capture, Steam's, and a note),
  2. the files from game/ in the repo: copied, or applied to the Steam file when they are
     changes (<file>.patch, see patch_text.py),
  3. the language packs into lang\<code>\: the installed language and the language
     depots downloaded next to it are captured into captured/<code>/ if they are not there
     yet, then each pack of lang/ that has a capture is assembled with our changes (see
     languages.py; a fan translation on any captured language when its base is not there,
     languages.build_base), and lang\root.txt names the root's language (the launcher's
     fallback, src/LocoFix/language.cpp),
  4. the licence text (NOTICES): LICENSE as OpenLocoland-LICENSE.txt, and the players' guides (GUIDES) into
     guides\ as plain text (docs/GUIDE.md as guides\GUIDE.txt ...); no drawing layer but LocoFix's own
     (LocoFixDraw) - dgVoodoo2 an older build put beside the exe is moved into draw\dgVoodoo\ (move_dgvoodoo_aside),
     and only --dev puts external/dgVoodoo2 there (the test rig's comparisons),
  5. LocoFix.dll - the C++ fixes from src/LocoFix (compiled when the sources changed, or the
     prebuilt one of --locofix),
  6. objects.res with the sound fix, vid\110.vid with the fort cannon frames and
     vid\450side.vid, the side tiles of the state bar, vid\464x2.vid and vid\464x3.vid, the
     minimap's frame for high screens, and vid\939edit.vid, the icons of the editor bar
     (patch_data.py),
  7. Locoland.exe = Steam.exe after the patches from patch_exe.py (LocoFix loading, launcher).
Then objects.res gets the values changed in game/objects.override/ (TSV tables, see
res_tool.py), the maps with a folder in game/maps.override/ get their changed objects
and every folder in game/maps.new/ is packed as a whole new map (map_tool.py; the campaigns'
maps of game/maps.new/custom_story/ into maps\custom_story\). The logs
go to logs\ of the target, made here (with the folder there the game writes
logs\error<date>.log by itself, LocoFix logs\LocoFix.log): the logs an older build's game left
in the root are moved into it.

Copying is incremental (skips files with the same size and date, or the same content), and the
patched and generated files are written only when they differ (generate). Results the game
writes itself (high score tables) are not overwritten once they exist in the target
folder. At the end clean_up removes what earlier versions left there and this build did not
write (DEVELOPERS.md "Updating"); the player's files are left alone.
"""
import argparse
import filecmp
import hashlib
import json
import os
import re
import shutil
import stat
import sys
import tempfile

# In the installer (tools/release.py, frozen by PyInstaller) the repository's files are unpacked
# into sys._MEIPASS with the same layout.
REPO = getattr(sys, "_MEIPASS", None) or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

sys.path.insert(0, os.path.join(REPO, "tools"))
import build_locofix  # noqa: E402
import edition_id  # noqa: E402
import languages  # noqa: E402
import map_tool  # noqa: E402
import patch_data  # noqa: E402
import patch_exe  # noqa: E402
import pages  # noqa: E402
import patch_text  # noqa: E402
import res_tool  # noqa: E402
import thanks  # noqa: E402
from safe_path import safe_relpath  # noqa: E402

STEAM = languages.STEAM
TARGET = os.path.join(os.path.dirname(REPO), "Locoland")

SKIPPED = {"steam.exe", "steam.cfg", "steam_appid.txt",
           "objects.res"}               # objects.res is written with the fix (patch_data.py)
FORT_CANNON = os.path.join("vid", "110.vid")   # written with the fix (patch_data.py)
MENU_BACKGROUND = os.path.join("vid", "465back.vid")   # written with the side column (patch_data.py)
SKIPPED_DIRS = {"video"}                # intros (the outro is a scene in maps/outro)
# the root of the game in Steam: the files and folders of the original; anything else there was
# added by the player (a DirectDraw wrapper, its settings...) and is not used
GAME_ROOT_FILES = {"steam.exe", "steam.cfg", "steam_appid.txt", "objects.res", "strings.ini"}
GAME_ROOT_DIRS = {"cursores", "fonts", "maps", "music", "vid", "video", "wav"}

# Known game versions. Each entry: {name, exe_sha256, patch_addresses?, notes}.
# - Steam: the official Steam release (2003-10-07), fully supported.
# - CD / beta-demo (Steamland): not yet in the table; add their SHA-256 and addresses when available.
#   The installer can run with --skip-hash on unknown exes; it will warn but try to proceed.
VERSIONS = {
    "steam": {
        "name": "Steam (2003-10-07)",
        "exe_sha256": "a31e9e512968d52352cb06c7e2a6c34e2a088175d86b38de6dd15e454f076020",
        "addresses": {
            "BASE": 0x400000,
            "IAT_LOAD_LIBRARY_A": 0x475104,
            "NEW_CODE": 0x474830,
            "START_DIALOG": 0x8ADB8,
            "START_BITMAP": 0x8B430,
            "call_site": 0x45952b,
            "winmain": 0x4186f0,
        },
        "notes": "Official Steam release. All patches verified."
    },
    # Future: add "cd", "beta-demo" entries here when their exes are analysed.
}

STEAM_VERSION = VERSIONS["steam"]
STEAM_EXE_SHA256 = STEAM_VERSION["exe_sha256"]

# The files of the Steam version our patches change, as the Polish and English depots have them
# (build 17481288; the Russian depot's after EDITION_FIXES). A file that differs - a file a player
# changed - is checked by placing the patches in it (modified_steam_files), and so is a patch of a
# file missing here.
ORIGINAL_SHA256 = {
    os.path.join("maps", "logo.lgc"): "6b055bf8124832bd334dc2f28d2566cc35a16876b80791c3c1d27c109196dce9",
    os.path.join("maps", "menu.lgc"): "0d1058f31ca2904660acc69e2e8fad7a433e5d2d93f5158884e5267dfb95fc39",
    os.path.join("maps", "script", "ai_default_event.lgc"): "68bc941092410b960b11701ebeed47f5f8b155fe035d6f0b5e428090458e94ab",
    os.path.join("maps", "script", "ai_default_event_inherit.lgc"): "32f33f0d631c29c02fef5dd4ffaa7137dd2abb007e0a524b024426dd0ae6ab7a",
    os.path.join("maps", "script", "ai_events.lgc"): "c874973e89c7720c8dcbbc2a90abc48ebf7ad021edc0ddbaead4965e40465999",
    os.path.join("maps", "script", "Captures.lgc"): "ceb396ca8e95385a5043d6d0f25ca44d78d64c140ea33e94f83cfc33e9d1a6b7",
    os.path.join("maps", "script", "basefunctions.lgc"): "a0ee8eb3865434c423a71b0df701ab8ec142ff0515cdafe05415f243dbd41397",
    os.path.join("maps", "script", "constants.lgc"): "4313d929e4ea9c082c246cc9dc0e5b75eb687deb8f9c4df9cad6913d27a3d72c",
    os.path.join("maps", "script", "debug_functions.lgc"): "c425230d5851b7c776cfaa2e025e8f498d20c88f1dea1b49daa9b0b2725f8c0f",
    os.path.join("maps", "script", "daynight.lgc"): "68227037b61ead468fb42720cfe90bfe59a9df588468a142fbff8f21d387a073",
    os.path.join("maps", "script", "dokeys.lgc"): "1eae42e74a6fea781b903da5115bfc5f24b1bf85954a931a49a48c24e660d76b",
    os.path.join("maps", "script", "export.lgc"): "1ff2bf46926dec161a461cf83d54cf293062fe03f9749300f66f1eca7414a6be",
    os.path.join("maps", "script", "gametact.lgc"): "b835965458d0d6ec6de75482096a8402ec75f1f3387bad08058d45b5964bd0e9",
    os.path.join("maps", "script", "header.lgc"): "369e60aa8b7027bf44ba95b943a0c0e7334d939ddb110456171463310a7efe6e",
    os.path.join("maps", "script", "initdefault.lgc"): "779bde2e9aa2606818647da9a1de590ad14b8d10a4b35afaaa49871779fb0f04",
    os.path.join("maps", "script", "reinforcement.lgc"): "41564f2adef7b6912976610a0d5ae719f0db225d69e7bcbcc9ec25147ca3c3e2",
    os.path.join("maps", "script", "setarmygamma.lgc"): "d9bcf8f4ea4d9bda9e05b4d1e87b0d88c573809093762f13d0cec8073cc5eb4e",
    os.path.join("maps", "script", "menuend.lgc"): "618e3a9df1e68af3a18b985e9c3bfa7601904de80be73cdd5dafb2925910d367",
    os.path.join("maps", "script", "menutact.lgc"): "ca2479c2ab512fe112ea937c9c9225d4649f3c80e3550ce3a7768c05ff366bda",
    os.path.join("maps", "script", "trainstact.lgc"): "68f7c0824b6e1720edec8db362a84d14d66316678e522a65fad4f2cd1c325d07",
    os.path.join("maps", "script", "trainstactfunctions.lgc"): "c6454480a5738d0af28dc7fa8df9967710e496752a869bd9e9b81038deceb5fb",
}
# A player's edit of a Steam script that is undone: the `#define KEYS_ENABLE` lines added to
# constants.lgc for the developer keys (no version of the game has one).
CONSTANTS_LGC = os.path.join("maps", "script", "constants.lgc")
KEYS_ENABLE_LINE = re.compile(rb"^[ \t]*#define[ \t]+KEYS_ENABLE\b[^\r\n]*(\r?\n|$)", re.M)
# An edition's own version of a game file, made the one of every other edition: game/editions/<edition>/<file>.patch
# turns the edition's file (its SHA-256 in tools/editions/<edition>.tsv) into COMMON_EDITION's (its SHA-256 there),
# before our patches. The Russian Steam depot ships six scripts of an earlier build of the game - the end screen's
# score table, mission 5's day and night sounds, mission 7's flies, the menu's name entry and score line, the intro's
# movie names (docs/dev/changes.md 354) - and a network match compares the scripts: two clean copies, one of the
# Russian depot, refused each other (maps\script, the script's logic). test_edition_files.py fails when two
# editions' files a match compares differ without a fix here.
EDITIONS_DIR = "editions"   # in game/: not files of the game (game_files leaves it out)
EDITION_FIXES = os.path.join(REPO, "game", EDITIONS_DIR)
COMMON_EDITION = "en-steam"
# An edition's file kept as its own on purpose: game/editions/<edition>/kept.txt, a line each, "<path>  <why>" (#
# comments). A mission's own script so kept (the Russian l05.lgc, l07.lgc, should their single game stay as it was)
# makes a match on that very mission refuse the other editions - its script is compared as the map's -, and a map
# made from that mission keeps its own script (maps.new: cliffwood.lgc), which is compared. test_edition_files.py says
# each such file as a deliberate exception, and fails for one that has a fix too or no longer differs.
EDITION_KEPT = "kept.txt"


def edition_kept():
    """{(edition, normcased path): why} of every edition's kept.txt."""
    kept = {}
    for code in sorted(os.listdir(EDITION_FIXES)) if os.path.isdir(EDITION_FIXES) else []:
        path = os.path.join(EDITION_FIXES, code, EDITION_KEPT)
        if not os.path.isfile(path):
            continue
        for line in open(path, encoding="utf-8-sig").read().splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            name, _, why = line.partition("  ")
            kept[(code, os.path.normcase(name.strip()))] = why.strip() or "(no reason given)"
    return kept
MODIFIED_FILES = ("Locoland's files in {path} differ from those OpenLocoland knows and our changes cannot be "
                  "placed in them: {files}. Restore them in Steam: Locoland > Properties > Installed Files > "
                  "Verify integrity of game files, then build again (OpenLocoland has its own Cheats option "
                  "for the developer keys) - or build with --skip-verify, which leaves these files as they "
                  "are, without our changes.")
# What of ours each patched Steam file carries: named when the file is left as the player's
# (skip_verify). The keys are Setup's too ("feature_<key>" of installer.TEXTS).
FEATURES = {
    os.path.join("maps", "logo.lgc"): "intro",
    os.path.join("maps", "menu.lgc"): "custom_maps",
    os.path.join("maps", "script", "basefunctions.lgc"): "custom_play",
    os.path.join("maps", "script", "header.lgc"): "custom_play",
    os.path.join("maps", "script", "initdefault.lgc"): "custom_play",
    os.path.join("maps", "script", "menuend.lgc"): "custom_play",
    os.path.join("maps", "script", "menutact.lgc"): "esc_menu",
    os.path.join("maps", "script", "constants.lgc"): "cheats",
    os.path.join("maps", "script", "dokeys.lgc"): "cheats",
    os.path.join("maps", "script", "debug_functions.lgc"): "dev_texts",
    os.path.join("maps", "script", "trainstactfunctions.lgc"): "dev_texts",
}
FEATURE_TEXTS = {
    "intro": "the intro without the movies (the game looks for them - they are not copied - and logs an error)",
    "custom_maps": "the custom maps page and the map editor in the menu, the All missions option",
    "custom_play": "the custom maps' own objectives, scores and the way back to their page",
    "esc_menu": "the custom maps' Esc menu (their briefing, restart, BACK TO THE EDITOR)",
    "cheats": "the Cheats option (the developer keys)",
    "dev_texts": "the translated texts of the developer mode",
    "other": "our changes of it",
}
MODIFIED_STEAM = ("Steam.exe in {path} is not the original file of the game (it was changed or replaced). "
                  "Restore the original in Steam: Locoland > Properties > Installed Files > Verify integrity "
                  "of game files, then build again.")
DGVOODOO = ["DDraw.dll", "D3DImm.dll"]  # the game only uses DirectDraw/Direct3D 7
# The game draws through LocoFixDraw, LocoFix's own drawing layer (src/LocoFix/draw_layer.cpp); Setup carries no
# other. A player may put another one into a folder of its own, draw\<name>\, with a short description
# (DRAW_INFO; docs/GUIDE.md "Other drawing layers"), and the launcher lists it. dgVoodoo2, which every install up to
# v0.2.14 put beside the exe, is moved there by an update (move_dgvoodoo_aside), so it stays selectable; a --dev
# build puts the repository's copy (external/dgVoodoo2) there for the comparisons of the test rig.
DRAW = "draw"
DRAW_INFO = "layer.ini"
DGVOODOO_FOLDER = os.path.join(DRAW, "dgVoodoo")
# what the installs up to v0.2.14 put beside the exe for dgVoodoo2 (the notice under the name build.py gave it)
DGVOODOO_ROOT = DGVOODOO + ["dgVoodoo.conf", "dgVoodoo2-NOTICE.txt"]
DGVOODOO_DEV = {"DDraw.dll": "DDraw.dll", "D3DImm.dll": "D3DImm.dll", "dgVoodoo.conf": "dgVoodoo.conf",
                "dgVoodoo2-NOTICE.txt": "NOTICE.md"}   # --dev: {name in draw\dgVoodoo: external/dgVoodoo2's file}
# The licence texts in the root of every built and installed game: {name in the game folder: the
# repository's file, copied as it is}. Our licence (GPLv3, our work only - the game is its rights
# holders') under a name that says whose it is. One source each, in the repository; the original's own
# license.txt / readme.txt of some editions are not these names and are never copied (not GAME_ROOT_FILES).
NOTICES = {"OpenLocoland-LICENSE.txt": "LICENSE"}
# The players' guides in the game folder (docs/dev/maps-folders.md, changes.md 501): the repository's text as it is
# (UTF-8 Markdown, read as plain text - no converter), under .txt so any Windows opens it with a double-click. Only in
# a build with LocoFix: they describe what it brings. A guide no longer listed is removed at an update (unit guides\).
GUIDES_DIR = "guides"
GUIDES = {"GUIDE.txt": "docs/GUIDE.md", "PRZEWODNIK.txt": "docs/PRZEWODNIK.md", "MODDING.txt": "docs/MODDING.md"}
# A Steam.exe of another version (skip_verify: the English beta/demo, the Italian CD) is installed
# as it is (build_as_is): our exe patches and LocoFix fit only the Steam exe, and the rest of ours
# needs LocoFix - the script patches call its externs (the custom maps page, the editor's entry) or
# include its option files (cheats.lgc), the added VIDs and their pictures are drawn by it, the new
# maps are reached only through its custom maps page or --test-map, the packs of lang\ are read
# only through it (language.cpp), the editor's help pages and data are its editor's. What goes in:
# the game's own files unchanged (its intros, its own language, objects.res without the sound fix),
# Locoland.cfg (the name the exe reads as Locoland.exe) and logs\. No drawing layer: LocoFixDraw is LocoFix's, so
# such a game draws through Windows' own DirectDraw, or through a wrapper the player puts beside the exe - the
# dgVoodoo2 an install up to v0.2.14 put there stays there (draw\ is LocoFix's: no LocoFix reads it here).
AS_IS = "Steam.exe is not the Steam version of 2003-10-07: installed as it is"
AS_IS_NOTE = (AS_IS + " - no fixes, launcher options, editor, custom maps page. Left out (they need LocoFix, "
              "which runs only with the Steam exe): LocoFix.dll, the script patches of game/ and of the language "
              "packs, the launcher's option scripts and notice, game/objects.override and the pictures made for "
              "it, the new maps of game/maps.new (reached only through the custom maps page or --test-map), the "
              "language packs (lang\\, read only through LocoFix), the editor's help pages and data, the editor "
              "shortcut; and the data fixes (objects.res's sounds, the fort cannon, mission 11's rail) - the game's "
              "own files as they are, with its intros and its own language, Locoland.cfg, the licence "
              "texts and logs\\; it draws through Windows' own DirectDraw (or a wrapper put beside the exe)")
AS_IS_GAME = ["Locoland.cfg"]   # of game/: what works on any exe
AS_IS_SKIPPED = {"steam.exe", "steam.cfg", "steam_appid.txt"}   # Steam.exe goes in as Locoland.exe
# The clean-up after the build (clean_up; DEVELOPERS.md "Updating"). Files earlier versions put
# into the target that no build writes now: the Steam launcher's files (0.1 copied them), the DLLs
# of older dgVoodoo set-ups, the Steam intros of video\ (0.1 copied the folder) and the logo clip
# video\openlocoland.wmv of the test builds after v0.2.0 (the intro's logo is the title board now,
# vid\481logo.vid); the folder itself goes when it is empty.
OBSOLETE = ["Steam.exe", "steam.cfg", "steam_appid.txt", "D3D8.dll", "D3D9.dll", "dgVoodooCpl.exe",
            os.path.join("video", "publisher1.wmv"), os.path.join("video", "publisher2.wmv"),
            os.path.join("video", "developer.wmv"), os.path.join("video", "intro.wmv"),
            os.path.join("video", "openlocoland.wmv"),
            # the CUSTOM CAMPAIGNS page's text page "none yet" (v0.2.14 betas), a page of campaigns since
            os.path.join("maps", "campaign.lst"), os.path.join("maps", "campaign1.txt")]
# the developer helpers of game/: copied only by --dev, without it removed like OBSOLETE
DEV_FILES = ["run_map.cmd", "edit_map.cmd"]
LOGS = "logs"   # the folder of the logs in the target
# the logs of the game (error.log, error<date> <time>.log), of LocoFix and of the installer that
# an older build left in the root of the target
ROOT_LOG = re.compile(r"^(error(\d{4}-\d\d-\d\d \d\dh\d\dm\d\d)?|locofix|install)\.log$", re.I)
# Folders that only the build fills: a file there it did not write is from an older layout (the
# help pages of before, loose in maps\, go with the other numbered pages: sweep_pages). A lang\<code>\ or maps\<name>\
# the build wrote nothing into this time (a pack not built, a player's map) is left alone.
OWNED_DIRS = ["lang", "editor"]
# what LocoFix's editor leaves when the game ends at the wrong moment: the scratch folder of a new
# map (maps\_new, _new2 ..., marked with editor_new.txt) and a save that did not finish (level_save.cpp)
SCRATCH_MARK = "editor_new.txt"
SCRATCH_DIR = re.compile(r"^_new\d*$", re.I)
SAVING = ".saving"
# never removed, whatever a list says: the player's own (with player_data: the high scores); maps\custom_maps\custom.lst
# is the custom maps page's list, which LocoFix writes from the folders of maps\ (custom_maps.cpp; maps\custom.lst up to
# v0.2.15-beta.4, OLD_LISTS); editor_favourites.txt the editor palette's nine favourites (changes.md 492, written by
# LocoFix, never by a build)
CUSTOM_MAPS = os.path.join("maps", "custom_maps")   # the players' maps, and the maps of the release SHIPPED_CUSTOM
PLAYER_FILES = {os.path.join(CUSTOM_MAPS, "custom.lst"), "OpenLocoland.json", "Locoland.cfg", "editor_favourites.txt"}
# The maps of game/maps.new that go into maps\custom_maps\<name>\ (changes.md 665; up to v0.2.15-beta.4 into
# maps\<name>\, which an update takes away when nothing of the player's is in it: move_old_maps), spelled as here: in
# capitals, so they stand out among the players' maps (match_case makes an older spelling on disk this one). Their
# paths stay maps\<name>\... (LocoFix maps_place.h shipped_custom, the same list). SHIPPED_KEYS: the same in lower
# case, for comparing.
SHIPPED_CUSTOM = ("SANDBOX", "PERMAFROST", "CLIFFWOOD")
SHIPPED_KEYS = tuple(n.lower() for n in SHIPPED_CUSTOM)
# A copy of a map of ours the player changed is kept beside ours under its name with this (PERMAFROST_OLD,
# then PERMAFROST_OLD_2 ...: free_map_name).
OLD_SUFFIX = "_OLD"
# The maps an update takes away (retire_old_maps): POLIGON (maps\sandbox\, shipped up to v0.2.15-beta.4; a test build
# of changes.md 666 moved it into maps\custom_maps\sandbox\) and the try-out map's folder of the test builds before
# it was named SANDBOX (ironford). Each: its folder's key, the name a copy the player changed is kept under (with
# OLD_SUFFIX), and the files a version of ours put in it.
RETIRED_MAPS = {
    "sandbox": ("sandbox", {"sandbox.map", "sandbox.vid", "sandbox.lgc", "brief.lst", "brief.txt", "brief2.txt",
                            "loose.txt", "objectives.txt", "win.txt", "hiscores.txt", "pvp_only.txt"}),
    "ironford": ("SANDBOX", {"ironford.map", "ironford.vid", "ironford.lgc", "brief.lst", "brief.txt", "brief2.txt",
                             "loose.txt", "objectives.txt", "win.txt", "hiscores.txt"}),
}
# The tests' map (POLIGON's files under a name never shipped): only a --dev build installs it, into
# maps\custom_maps\rigtest\.
TEST_MAPS = os.path.join(REPO, "tools", "test_maps")
PVP_LIST = os.path.join(CUSTOM_MAPS, "pvp.lst")      # LocoFix mp_maps.h PVP_LIST
# The lists that lay in the root of maps\ up to v0.2.15-beta.4, and where they are now (move_old_lists): pvp.lst's
# lines carried over into the new one (merge_player_lists, copy_list), custom.lst written anew by the game.
OLD_LISTS = {os.path.join("maps", "pvp.lst"): PVP_LIST, os.path.join("maps", "custom.lst"): os.path.join(CUSTOM_MAPS, "custom.lst")}
# Our lists a player may add lines to by hand - maps\custom_maps\pvp.lst, the maps of network matches ("<map> = <title>" a line):
# an update writes ours and keeps theirs (merge_player_list). "shipped": the SHA-256 of every version a build wrote,
# so a file still one of them was never changed and is replaced as it is; "titles": the titles those versions gave
# our maps, so an older title of ours is not taken for the player's own. A change of the list adds its version here
# (tools/test_player_lists.py checks that the repository's is listed).
PLAYER_LISTS = {
    PVP_LIST: {
        "shipped": {
            "d40aeef33c4a4d3e679a0d8671351f534a56bf89bd384fda3d07d9f2587bee0a",   # SANDBOX
            "e95edd52be76586ab6a108bea79db2a575ea9168d4e2aa390f85cebe01ecf667",   # + PERMAFROST
            "be9bf8a43516d50f530b8dd6a656f79a291651fa6232c092aaf260e06334638d",   # + CLIFFWOOD (maps\pvp.lst)
            "ad2fd721cb875df872f2183c35ecfd0268840535f592901d550ce00e3ab9840f",   # in custom_maps\, POLIGON
            "ca555048f76c79a040c7f5352d57dba98013a148c2fa694c26a51bfa68926c8d",   # without POLIGON (666)
            "90f3a548a53e82654df596ed2c29c5098b4d8a0bc9314e402cfa622666caff2d",   # the maps' folders in capitals
        },
        "titles": {
            b"maps\\sandbox\\sandbox.map": {b"SANDBOX", b"POLIGON"},
            b"maps\\permafrost\\permafrost.map": {b"PERMAFROST"},
            b"maps\\cliffwood\\cliffwood.map": {b"CLIFFWOOD"},
        },
    },
}
# The lines of PLAYER_LISTS an update takes out whatever their title: POLIGON's path, which is the try-out map
# SANDBOX's now (any case), never a match map; the player's POLIGON is kept as sandbox_OLD (retire_old_maps).
RETIRED_LINES = {b"maps\\sandbox\\sandbox.map"}
PLAYER_LISTS_NC = {os.path.normcase(rel): known for rel, known in PLAYER_LISTS.items()}
# The game's settings file a player may change by hand - Locoland.cfg, read by the game at its start (the first
# resolution, the start dialog): an update keeps a changed one and adds only the keys a version of ours brings new
# (merge_player_settings); a file still one of the versions we shipped ("shipped", their SHA-256 as PLAYER_LISTS'; a
# change of ours adds its own, tools/test_player_lists.py checks it) is replaced by ours.
PLAYER_SETTINGS = {
    "Locoland.cfg": {
        "shipped": {
            "dfdcffca27dbd5e3521103795095943a3c5d0924c913f2e8f18c602ca29aef4d",   # 0.1 - 0.2.x
        },
    },
}
PLAYER_SETTINGS_NC = {os.path.normcase(rel): known for rel, known in PLAYER_SETTINGS.items()}
OBJECTS_OVERRIDE = "objects.override"   # in game/: changed values of objects.res (res_tool.py)
MAPS_OVERRIDE = "maps.override"         # in game/: changed objects of maps (map_tool.py)
MAPS_NEW = "maps.new"                   # in game/: whole new maps (map_tool.py new)
# the players' campaigns: maps\custom_story\<campaign>\campaign.ini (and so in game/maps.new/); up to
# v0.2.15-beta.1 a campaign was a folder of maps\ itself (clean_up's move_old_campaigns)
CAMPAIGNS = "custom_story"
CAMPAIGN_INI = "campaign.ini"
EDITOR_DATA = "editor"                  # in game/: the editor's palette (patch_data.make_editor_palette)
# the player's own textures for the editor's Paint tool: a folder of theirs, never in OWNED_DIRS
OWN_TEXTURES = os.path.join("mods", "textures")
# its note: the build's one file there (languages.textures_readme), written again by every build and
# update; LocoFix skips it (editor_ground.cpp OWN_README), everything else in the folder is the player's
OWN_README = "_README.txt"
LOGO_PNG = os.path.join(REPO, "tools", "icon", "openlocoland_logo.png")   # the project's logo (just_Martin): the
                                        # intro's title board vid\481logo.vid (patch_data.make_logo_board) and Setup's header
BASE_MAP = "base.json"                  # in a folder of maps.new: the game's map it is made from (new_map)
MAP_MODEL = {"map.json", "objects.tsv", "groups.txt", "grid.txt", "vids.tsv",
             "vid_animations.tsv"}      # an unpacked .map, packed as <name>.map

# Output exe name (must stay Locoland.exe for config/registry compatibility: <exe>.cfg -> Locoland.cfg)
OUTPUT_EXE = "Locoland.exe"
# the files of ours in the target's root, which the clean-up never takes for a file of the Steam
# folder an older build copied (clean_up's `ours`, with the names of game/'s root; installer.py too); dgVoodoo2's
# of the installs up to v0.2.14 too, which an update moves into draw\ or, installed as it is, leaves there
FOLDERS_NOTE = "_README.txt"   # what lies where in the game folder (languages.folders_readme), in the game's language
OWN_ROOT_FILES = DGVOODOO_ROOT + list(NOTICES) + ["LocoFix.dll", OUTPUT_EXE, FOLDERS_NOTE]


def player_data(rel_path):
    """High score tables, which the game overwrites itself while playing."""
    name = os.path.basename(rel_path).lower()
    return rel_path.lower().startswith("maps") and name in ("hiscores", "hiscores.txt")


def english_files():
    """The English capture's language files by their normcased path in the game folder: they make
    the root of the game English whatever language Steam has installed. Empty without one."""
    folder = os.path.join(languages.CAPTURED, "en")
    out = {}
    for directory, _, files in os.walk(folder):
        for f in files:
            rel = safe_relpath(os.path.join(directory, f), folder)
            if languages.is_language_file(rel):
                out[os.path.normcase(rel)] = os.path.join(directory, f)
    return out


ROOT_LANGUAGE = os.path.join("lang", "root.txt")   # the code of the root's language (language.cpp)


def root_language(steam):
    """The language of the Steam copy's own files (the root's without an English capture): the one
    Steam installed, or the capture whose strings.ini is the Steam folder's. None if unknown."""
    code = languages.steam_language(steam) or languages.edition_language(steam)
    if code:
        return code
    try:
        data = patch_text.read(os.path.join(steam, "strings.ini"))
    except OSError:
        return None
    return next((c for c in languages.FALLBACK_BASES if languages.captured(c) and os.path.isfile(
        os.path.join(languages.CAPTURED, c, "strings.ini")) and
        patch_text.read(os.path.join(languages.CAPTURED, c, "strings.ini")) == data), None)


def game_files(game):
    """Files of game/ relative to it, without the objects.res and map overrides and the editions' fixes."""
    for directory, subdirs, files in os.walk(game):
        if directory == game:
            subdirs[:] = [d for d in subdirs
                          if d.lower() not in (OBJECTS_OVERRIDE, MAPS_OVERRIDE, MAPS_NEW, EDITOR_DATA, EDITIONS_DIR)]
        for f in files:
            yield safe_relpath(os.path.join(directory, f), game)


def map_overrides(game, steam):
    """{map file relative to the game folder: override folder} of game/maps.override/: a
    folder <name> stands for maps/<name>/<name>.map or maps/<name>.map."""
    found = {}
    root = os.path.join(game, MAPS_OVERRIDE)
    for name in sorted(os.listdir(root)) if os.path.isdir(root) else []:
        for rel in (os.path.join("maps", name, name + ".map"), os.path.join("maps", name + ".map")):
            if os.path.isfile(os.path.join(steam, rel)):
                found[rel] = os.path.join(root, name)
                break
        else:
            sys.exit(f"game/{MAPS_OVERRIDE}/{name}: the game has no map {name}")
    return found


def new_maps(game, target, counter):
    """Packs every folder of game/maps.new/ as maps/<name>/<name>.map: the folder is the
    unpacked map (map.json, ...), its vid/ is the unpacked image (<name>.vid) and every
    other file is a mission file (the script, texts) copied next to them - the high score
    files only while the game has not written them yet. The folder CAMPAIGNS holds the players'
    campaigns (docs/dev/formats.md "Campaigns"): each of its folders with a campaign.ini has its
    own files copied to maps/custom_story/<campaign>/ and each of its subfolders packed so as
    maps/custom_story/<campaign>/<map>/<map>.map. A ground that takes part of a picture of the
    game (vid.json's "base", map_tool.py cut-base) takes it from the game being built - the
    player's own copy. Returns the names."""
    root = os.path.join(game, MAPS_NEW)
    built = []
    for name in sorted(os.listdir(root)) if os.path.isdir(root) else []:
        folder = os.path.join(root, name)
        out = os.path.join(target, CUSTOM_MAPS if name.lower() in SHIPPED_KEYS else "maps", name)
        if os.path.isdir(folder) and os.path.isfile(os.path.join(folder, CAMPAIGN_INI)):
            sys.exit(f"game/{MAPS_NEW}/{name}: a campaign goes into game/{MAPS_NEW}/{CAMPAIGNS}/{name}/")
        if name.lower() == CAMPAIGNS:
            for campaign in sorted(os.listdir(folder)):
                where = os.path.join(folder, campaign)
                if not os.path.isfile(os.path.join(where, CAMPAIGN_INI)):
                    sys.exit(f"game/{MAPS_NEW}/{CAMPAIGNS}/{campaign}: no {CAMPAIGN_INI}")
                place = os.path.join(out, campaign)
                for entry in sorted(os.listdir(where)):
                    path = os.path.join(where, entry)
                    if os.path.isdir(path):
                        new_map(path, entry, os.path.join(place, entry), target, counter)
                        built.append(os.path.join(name, campaign, entry))
                    elif not player_data(safe_relpath(os.path.join(place, entry), target)):
                        copy(path, os.path.join(place, entry), counter)
            continue
        new_map(folder, name, out, target, counter)
        if name.lower() in HIDDEN_MAPS:
            hide(out)
        built.append(os.path.join("custom_maps", name) if name.lower() in SHIPPED_KEYS else name)
    return built


def new_map(folder, name, out, target, counter):
    """The unpacked map `folder` as <out>/<name>.map (see new_maps). A folder with base.json in place of
    map.json is a map made from one of the game's (docs/dev/formats.md "A map made from a mission"): the
    player's own copy of that map (the game being built) with the folder's objects.tsv applied as
    maps.override applies one."""
    rel_name = safe_relpath(folder, os.path.dirname(os.path.dirname(folder)))
    base = os.path.join(folder, BASE_MAP)
    if os.path.isfile(base):
        try:
            source = json.load(open(base, encoding="utf-8"))["map"]
        except (ValueError, KeyError, TypeError):
            sys.exit(f"game/{MAPS_NEW}/{rel_name}/{BASE_MAP}: no \"map\" (the game's map it is made from)")
        parts = str(source).replace("\\", "/").split("/")
        if not str(source).lower().endswith(".map") or any(p in ("", ".", "..") or ":" in p for p in parts):
            sys.exit(f"game/{MAPS_NEW}/{rel_name}/{BASE_MAP}: \"map\" must be a .map of the game folder, as maps\\l17\\l17.map")
        source = os.path.join(target, *parts)
        if not os.path.isfile(source):
            sys.exit(f"game/{MAPS_NEW}/{rel_name}: the game has no {os.path.join(*parts)} to make it from")
        generate(counter, lambda path: map_tool.apply_map(source, folder, path, os.path.join(target, "objects.res")),
                 os.path.join(out, name + ".map"))
    elif not os.path.isdir(folder) or not os.path.isfile(os.path.join(folder, "map.json")):
        sys.exit(f"game/{MAPS_NEW}/{rel_name}: no map.json (make it with map_tool.py new)")
    else:
        generate(counter, lambda path: map_tool.pack(folder, path), os.path.join(out, name + ".map"))
    vid = os.path.join(folder, "vid")
    if os.path.isfile(os.path.join(vid, "vid.json")):
        generate(counter, lambda path: map_tool.pack(vid, path, target), os.path.join(out, name + ".vid"))
    for directory, subdirs, files in os.walk(folder):
        rel = safe_relpath(directory, folder)
        if rel == ".":
            subdirs[:] = [d for d in subdirs if d.lower() != "vid"]
        for f in files:
            if rel == "." and (f.lower() in MAP_MODEL or f.lower() == BASE_MAP):
                continue
            dst = os.path.join(out, f) if rel == "." else os.path.join(out, rel, f)
            if player_data(safe_relpath(dst, target)) and os.path.exists(dst):
                continue   # the high scores of a map: the game writes them
            copy(os.path.join(directory, f), dst, counter)


HIDDEN_MAPS = ("template",)   # the editor's template: File > New takes its script and texts, nobody opens it


def hide(folder):
    """Marks `folder` hidden (Windows), so Explorer and the editor's Load dialog do not list it."""
    if os.name != "nt" or not os.path.isdir(folder):
        return
    import ctypes
    path = os.path.abspath(folder)
    attrs = ctypes.windll.kernel32.GetFileAttributesW(path)
    if attrs != -1 and attrs != 0xFFFFFFFF and not attrs & 0x2:
        ctypes.windll.kernel32.SetFileAttributesW(path, attrs | 0x2)


def identify_version(steam):
    """Identify the game version by its Steam.exe SHA-256. Returns (version_key, version_info) or (None, None)."""
    try:
        data = open(os.path.join(steam, "Steam.exe"), "rb").read()
    except OSError:
        return None, None
    sha = hashlib.sha256(data).hexdigest()
    for key, info in VERSIONS.items():
        if info["exe_sha256"] == sha:
            return key, info
    return None, None


def foreign_exe(steam, version=None):
    """Whether the folder's Steam.exe is there and not the known one: a game installed as it is
    (build_as_is, with skip_verify; without it build() stops)."""
    return os.path.isfile(os.path.join(steam, "Steam.exe")) and not steam_exe_original(steam, version)


def steam_exe_original(steam, version=None, skip_verify=False):
    """Whether Steam.exe of the folder matches a known version (or any exe if skip_verify)."""
    try:
        data = open(os.path.join(steam, "Steam.exe"), "rb").read()
    except OSError:
        return False
    if skip_verify:
        return True
    if version:
        return hashlib.sha256(data).hexdigest() == version["exe_sha256"]
    return hashlib.sha256(data).hexdigest() == STEAM_EXE_SHA256


_told = set()   # what was logged once: (the Steam file, what)


def tell_once(path, what, line):
    if (os.path.normcase(os.path.abspath(path)), what) not in _told:
        _told.add((os.path.normcase(os.path.abspath(path)), what))
        print(line)


def known_sha256(rel):
    return {os.path.normcase(k): v for k, v in ORIGINAL_SHA256.items()}.get(os.path.normcase(rel))


_edition_fixes = None


def edition_fixes():
    """{normcased game path: [(fix file, edition, SHA-256 of the edition's file, SHA-256 of COMMON_EDITION's)]}
    of EDITION_FIXES. A fix of a file the manifests do not list, or one they list the same in both editions, stops
    the build: it would change nothing, or something nobody checked."""
    global _edition_fixes
    if _edition_fixes is not None:
        return _edition_fixes
    known = edition_id.manifests()
    common = {p.lower(): sha for p, (_, sha) in known.get(COMMON_EDITION, ({}, {}))[1].items()}
    fixes = {}
    for code in sorted(os.listdir(EDITION_FIXES)) if os.path.isdir(EDITION_FIXES) else []:
        own = {p.lower(): sha for p, (_, sha) in known.get(code, ({}, {}))[1].items()}
        folder = os.path.join(EDITION_FIXES, code)
        for directory, _, files in os.walk(folder):
            for f in files:
                if os.path.normcase(os.path.join(directory, f)) == os.path.normcase(os.path.join(folder, EDITION_KEPT)):
                    continue   # the edition's files kept as its own on purpose (edition_kept)
                fix = os.path.join(directory, f)
                name = patch_text.target_name(safe_relpath(fix, folder))
                key = (name or "").lower()
                if not name or not name.endswith(".lgc") or key not in own or key not in common or own[key] == common[key]:
                    sys.exit(f"{safe_relpath(fix, REPO)}: not a change of a script {code} and {COMMON_EDITION} "
                             "both have, different (tools/editions/)")
                fixes.setdefault(os.path.normcase(name), []).append((fix, code, own[key], common[key]))
    _edition_fixes = fixes
    return fixes


def common_file(path, rel, data):
    """`data`, the content of the Steam file `rel` (at `path`), as every edition has it: an edition's own
    version (EDITION_FIXES) made COMMON_EDITION's - checked by its SHA-256 -, anything else as it is."""
    fixes = edition_fixes().get(os.path.normcase(rel))
    if not fixes:
        return data
    sha = hashlib.sha256(data).hexdigest()
    for fix, code, before, after in fixes:
        if sha != before:
            continue
        common = patch_text.apply_patch(data, patch_text.read(fix), rel)
        if hashlib.sha256(common).hexdigest() != after:
            sys.exit(f"{safe_relpath(fix, REPO)}: does not make {rel} the file of {COMMON_EDITION}")
        tell_once(path, "edition", f"{rel}: the {code} edition's own version, made the one of every other "
                                   f"edition ({safe_relpath(fix, REPO)})")
        return common
    return data


def steam_original(steam, path):
    """The content of a Steam file our changes apply to; maps\\script\\constants.lgc with the
    `#define KEYS_ENABLE` lines of a player left out; an edition's own version of a script as every
    edition has it (common_file)."""
    data = patch_text.read(path)
    rel = safe_relpath(path, steam)
    if os.path.normcase(rel) == os.path.normcase(CONSTANTS_LGC):
        undone = KEYS_ENABLE_LINE.sub(b"", data)
        if undone != data:
            tell_once(path, "keys", f"{CONSTANTS_LGC}: the Steam file's #define KEYS_ENABLE left out "
                                    "(the developer keys are the launcher's Cheats option)")
        data = undone
    return common_file(path, rel, data)


def steam_changes():
    """(change file, Steam file) of every patch applied to a file of the Steam folder: the patches
    of game/ and the script patches of the language packs (the language texts' patches apply to
    the captured files)."""
    changes = [(os.path.join(REPO, "game", rel), patch_text.target_name(rel))
               for rel in game_files(os.path.join(REPO, "game")) if rel.endswith(".patch")]
    for code in languages.packs():
        for rel, path in languages.pack_files(code):
            if path.endswith(".patch") and not languages.is_language_file(patch_text.target_name(path)):
                changes.append((os.path.join(languages.LANG, code, rel), patch_text.target_name(path)))
    return changes


def modified_steam_files(steam):
    """The Steam files our patches cannot be placed in: {relative path: [(change file, why)]},
    sorted by path - empty when every patch applies. A file with the known SHA-256 takes its
    patches as it is; another one (another depot's, or changed by a player) is tried with each
    patch that targets it, and when all of them apply it is logged once ("not the known Steam
    file, our changes still apply"). build.py and Setup decide with it."""
    bad, unknown = {}, set()
    for change, name in steam_changes():
        path = os.path.join(steam, name)
        try:
            data = steam_original(steam, path)
            if hashlib.sha256(data).hexdigest() == known_sha256(name):
                continue
            unknown.add(name)
            patch_text.changed_file(change, path, data)
        except OSError:
            bad.setdefault(name, []).append((change, "the file is missing"))
        except patch_text.PatchError as e:
            bad.setdefault(name, []).append((change, e.short()))
        except ValueError as e:
            bad.setdefault(name, []).append((change, str(e)))
    for name in sorted(unknown - set(bad), key=str.lower):
        tell_once(os.path.join(steam, name), "unknown", f"{name}: not the known Steam file, our changes still apply")
    return {name: bad[name] for name in sorted(bad, key=str.lower)}


def describe_modified(modified, sep="; "):
    """The files of modified_steam_files with the changes that cannot be placed, for a message:
    'maps\\logo.lgc (game\\maps\\logo.lgc.patch: change 2 of 4 (line 57: ...): not found)'."""
    return sep.join(f"{name} ({', '.join(f'{safe_relpath(change, REPO)}: {why}' for change, why in problems)})"
                    for name, problems in modified.items())


def feature_of(name):
    """The key of FEATURES (FEATURE_TEXTS, Setup's feature_<key>) of a Steam file our patches change."""
    return {os.path.normcase(k): v for k, v in FEATURES.items()}.get(os.path.normcase(name), "other")


def unplaced_changes(modified):
    """The change files of modified_steam_files (normcased): left out with skip_verify."""
    return {os.path.normcase(change) for problems in modified.values() for change, _ in problems}


def foreign_root_entries(steam):
    """The files and folders of the Steam folder's root that are not the game's own (sorted)."""
    found = []
    for name in os.listdir(steam):
        known = GAME_ROOT_DIRS if os.path.isdir(os.path.join(steam, name)) else GAME_ROOT_FILES
        if name.lower() not in known:
            found.append(name)
    return sorted(found, key=str.lower)


WRITTEN = set()   # the files of the target this build wrote or found up to date (normcased, absolute)
# The numbered pages of a family (pages.py: maps\menu<n>.txt, menu<n>.lst, thanks*, editor_help\edithelp*, and the
# packs' lang\<code>\maps\ ones) are not written as files: build() collects them here - {the merged file relative to
# the target: {the page's name: its bytes}} - and writes one file a family at the end (changes.md 667). None: off
# (build_as_is, whose game has no LocoFix to hand the pages out, writes them as files).
PAGES = None
PAGES_ROOT = None


def collected_page(path, data):
    """True when `path` is a page of a family while build() collects them: its bytes (`data()`) kept for the merged
    file instead of a file."""
    if PAGES is None:
        return False
    full = os.path.normcase(os.path.abspath(path))
    if not full.startswith(PAGES_ROOT + os.sep):
        return False
    family = pages.family_of(os.path.relpath(full, PAGES_ROOT))
    if not family:
        return False
    PAGES.setdefault(os.path.normcase(family[0]), {})[family[1]] = data()
    return True


def wrote(*paths):
    """Records files as the build's own - those that are there."""
    for path in paths:
        if os.path.isfile(path):
            WRITTEN.add(os.path.normcase(os.path.abspath(path)))


def write(path, data):
    """patch_text.write_if_changed, recorded (a page of a family collected instead, collected_page)."""
    if collected_page(path, lambda: data):
        return 0
    changed = patch_text.write_if_changed(path, data)
    wrote(path)
    return changed


def generate(counter, make, *outputs):
    """Runs make(<a temporary path for each of `outputs`>) and puts each file it made at its
    output only when the content differs, so an unchanged one is not touched (recorded either way).
    Returns what make returned."""
    folder = tempfile.mkdtemp(prefix="openlocoland_")
    try:
        temps = [os.path.join(folder, f"{i}_{os.path.basename(out)}") for i, out in enumerate(outputs)]
        result = make(*temps)
        for temp, out in zip(temps, outputs):
            if os.path.isfile(temp):
                counter[0] += write(out, patch_text.read(temp))
        return result
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def written_files(target):
    """The files this build wrote into `target`, relative and normcased (the high scores and
    PLAYER_FILES left out: the player's, even where the build writes the first one)."""
    root = os.path.normcase(os.path.abspath(target))
    player = {os.path.normcase(f) for f in PLAYER_FILES}
    out = set()
    for path in WRITTEN:
        if os.path.dirname(path).startswith(root):
            rel = os.path.relpath(path, root)
            if rel not in player and os.path.basename(rel) not in ("hiscores", "hiscores.txt"):
                out.add(rel)
    return out


def unit_of_map(rel):
    """The map folder's name of a file of maps\\<name>\\ or maps\\custom_maps\\<name>\\ (lower case), else ""."""
    parts = os.path.normcase(rel).split(os.sep)
    if len(parts) > 3 and parts[:2] == ["maps", "custom_maps"]:
        return parts[2]
    return parts[1] if len(parts) > 2 and parts[0] == "maps" else ""


def unit(rel):
    """The folder a file belongs to for the clean-up: lang\\<code> or maps\\<name> (a pack, a map),
    otherwise the top folder of the target ("" for its root)."""
    parts = os.path.normcase(rel).split(os.sep)
    if len(parts) > 2 and parts[0] in ("lang", "maps"):
        return os.path.join(parts[0], parts[1])
    return parts[0] if len(parts) > 1 else ""


def clean_up(target, steam, previous=(), dev=False, foreign=(), ours=()):
    """Removes from `target`, after the build, what earlier versions put there that this build did
    not write (DEVELOPERS.md "Updating"): the files of `previous` (the list of the last install's
    OpenLocoland.json) in a pack or map this build wrote into, OBSOLETE and,
    without `dev`, DEV_FILES, the files of OWNED_DIRS and the help pages of maps\\ it did not
    write, the editor's scratch folders and unfinished saves, and the `foreign` files of the
    Steam folder an older build copied (the same size, not named in `ours`); the logs of the root
    go into logs\\. Never outside the target, inside the Steam folder, through a link, among the
    files just written or the player's (PLAYER_FILES, the high scores, logs\\). Each removal is
    printed (install.log). Returns the removed paths, relative."""
    root = os.path.normcase(os.path.realpath(target))
    steam_root = os.path.normcase(os.path.realpath(steam)) if steam else None
    written = written_files(target)
    units = {unit(rel) for rel in written}
    player = {os.path.normcase(f) for f in PLAYER_FILES}
    removed = []

    def inside(path, folder):
        try:
            return os.path.commonpath([path, folder]) == folder
        except ValueError:   # another drive
            return False

    if steam_root and (inside(root, steam_root) or inside(steam_root, root)):
        print("clean-up skipped: the target and the Steam folder overlap")
        return removed

    def allowed(rel):
        path = os.path.join(target, rel)
        real = os.path.normcase(os.path.realpath(path))
        key = os.path.normcase(os.path.normpath(rel))
        if real == root or not inside(real, root) or (steam_root and inside(real, steam_root)):
            return False
        if os.path.islink(path) or os.path.isjunction(path):
            return False
        if key in player or key.split(os.sep)[0] == LOGS or os.path.basename(key) in ("hiscores", "hiscores.txt"):
            return False
        return not any(w == key or w.startswith(key + os.sep) for w in written)

    def remove(rel, reason, folder=False):
        path = os.path.join(target, rel)
        if not (os.path.isdir(path) if folder else os.path.isfile(path)) or not allowed(rel):
            return
        shutil.rmtree(path) if folder else os.remove(path)
        removed.append(rel)
        print(f"removed {rel}{os.sep if folder else ''} ({reason})")

    def files_under(folder):
        for directory, _, files in os.walk(os.path.join(target, folder)):
            for f in files:
                yield safe_relpath(os.path.join(directory, f), target)

    kept_layer = {f.lower() for f in DGVOODOO_ROOT}
    for rel in previous:
        rel = os.path.normpath(rel)
        if unit(rel) == "" and rel.lower() in kept_layer:
            continue   # dgVoodoo2 of an install up to v0.2.14: moved into draw\ (move_dgvoodoo_aside) or the player's
        if os.path.normcase(rel) in {os.path.normcase(old) for old in OLD_LISTS}:
            continue   # a list at its old place: move_old_lists, once its lines are at the new place
        if pages.family_of(rel):
            continue   # a numbered page of before the merge: sweep_pages, which keeps a page the player edited
        if any(unit_of_map(rel) == retired for retired in RETIRED_MAPS):
            continue   # a map taken away: retire_old_maps, which keeps a folder with the player's files in it
        if unit(rel) in units:
            remove(rel, "no longer installed")
    for f in OBSOLETE + ([] if dev else DEV_FILES):
        remove(f, "obsolete")
    video = os.path.join(target, "video")   # 0.1 and the test builds after v0.2.0 made it; nothing writes it now
    if os.path.isdir(video) and not os.listdir(video) and allowed("video"):
        os.rmdir(video)
        removed.append("video")
        print(f"removed video{os.sep} (empty)")
    names = {f.lower() for f in ours}
    for f in foreign:
        if (f.lower() not in names and os.path.isfile(os.path.join(target, f)) and os.path.isfile(os.path.join(steam, f))
                and os.path.getsize(os.path.join(target, f)) == os.path.getsize(os.path.join(steam, f))):
            remove(f, "copied from the Steam folder by an older build, not the game's")
    for folder in OWNED_DIRS:
        for rel in list(files_under(folder)):
            if unit(rel) in units and not pages.family_of(rel):
                remove(rel, "an older layout")
    maps = os.path.join(target, "maps")
    for f in sorted(os.listdir(maps)) if os.path.isdir(maps) else []:
        if SCRATCH_DIR.match(f) and (os.path.isfile(os.path.join(maps, f, SCRATCH_MARK)) or (
                os.path.isdir(os.path.join(maps, f)) and not os.listdir(os.path.join(maps, f)))):   # or emptied by a run cut short
            remove(os.path.join("maps", f), "the editor's scratch folder", folder=True)
    for rel in list(files_under("maps")):
        if rel.lower().endswith(SAVING):
            remove(rel, "an unfinished save of the editor")
    removed += move_old_campaigns(target, previous, written, allowed)
    removed += move_old_maps(target, previous, written, allowed)
    removed += move_old_lists(target, allowed)
    removed += sweep_pages(target, written, allowed)
    # the folders the removals left empty (not the target's own top folders)
    for rel in removed:
        folder = os.path.dirname(os.path.join(target, rel))
        while (os.path.normcase(os.path.dirname(folder)) != os.path.normcase(os.path.abspath(target))
               and os.path.isdir(folder) and not os.listdir(folder)
               and allowed(safe_relpath(folder, target))):
            os.rmdir(folder)
            print(f"removed {safe_relpath(folder, target)}{os.sep} (empty)")
            folder = os.path.dirname(folder)

    logs = os.path.join(target, LOGS)
    for f in sorted(os.listdir(target)):
        if ROOT_LOG.match(f) and os.path.isfile(os.path.join(target, f)):
            if os.path.exists(os.path.join(logs, f)):
                remove(f, f"an old log, {LOGS}{os.sep} has a newer one")
            elif allowed(f):
                os.replace(os.path.join(target, f), os.path.join(logs, f))
                print(f"moved {f} -> {LOGS}{os.sep}")
    return removed


def move_old_campaigns(target, previous, written, allowed):
    """The old place of a campaign this build installed at maps\\custom_story\\<campaign>\\: up to
    v0.2.15-beta.1 Setup put it at maps\\<campaign>\\ (clean_up). That folder goes only when it holds
    nothing but files the last install's record (`previous`) lists - Setup's own - and the high score
    tables, which are copied to the same map's folder at the new place first (when it has none); a table
    the new place has already (another one) keeps the old folder. One file the record does not list (the
    player's) keeps the whole folder as it is: LocoFix lists a campaign of that name once, from the new place (campaigns.cpp), and
    the progress is the player's by the campaign's name, not its place. `written`: the files this build
    wrote (normcased); `allowed(rel)`: clean_up's guards. Returns the removed paths, relative."""
    listed = {os.path.normcase(os.path.normpath(r)) for r in previous}
    maps = os.path.join(target, "maps")
    folders = {f.lower(): f for f in (os.listdir(maps) if os.path.isdir(maps) else [])}
    moved = sorted({p.split(os.sep)[2] for p in written
                    if len(p.split(os.sep)) > 3 and p.split(os.sep)[:2] == ["maps", CAMPAIGNS]})
    removed = []
    for key in moved:
        name = folders.get(key)
        if not name or name.lower() == CAMPAIGNS:
            continue
        old = os.path.join("maps", name)
        old_path = os.path.join(target, old)
        if not os.path.isfile(os.path.join(old_path, CAMPAIGN_INI)) or not allowed(old):
            continue
        new = os.path.join("maps", CAMPAIGNS, name)
        files, theirs, scores = [], [], []
        for directory, subdirs, names in os.walk(old_path):
            if not subdirs and not names:
                theirs.append(safe_relpath(directory, target) + os.sep)   # an empty folder of the player's
            for f in names:
                rel = safe_relpath(os.path.join(directory, f), target)
                path = os.path.join(target, rel)
                if os.path.islink(path) or not allowed(os.path.dirname(rel)):
                    theirs.append(rel)
                elif f.lower() in ("hiscores", "hiscores.txt"):
                    scores.append(rel)
                elif os.path.normcase(os.path.normpath(rel)) in listed:
                    files.append(rel)
                else:
                    theirs.append(rel)
        moves = []
        for rel in scores:   # the player's high scores: to the same map at the new place
            dst = os.path.join(target, new, os.path.relpath(rel, old))
            if os.path.isfile(dst) and filecmp.cmp(os.path.join(target, rel), dst, shallow=False):
                continue
            if os.path.exists(dst) or not os.path.isdir(os.path.dirname(dst)):
                theirs.append(rel)
            else:
                moves.append((rel, dst))
        for rel, dst in moves:   # copied either way: the new place's game goes on with the player's tables
            shutil.copy2(os.path.join(target, rel), dst)
            print(f"copied {rel} -> {safe_relpath(dst, target)} (the campaign's new place)")
        if theirs:
            print(f"kept {old}{os.sep}: the campaign is at {new}{os.sep} now, the old folder holds files "
                  f"Setup did not put there ({', '.join(theirs[:4])}{', ...' if len(theirs) > 4 else ''})")
            continue
        for rel in files + scores:
            path = os.path.join(target, rel)
            os.chmod(path, stat.S_IWRITE | stat.S_IREAD)   # a read-only file too
            os.remove(path)
            removed.append(rel)
            print(f"removed {rel} (the campaign is at {new}{os.sep} now)")
    return removed


def free_map_name(target, name):
    """The name a copy of a map of ours the player changed is kept under: <name>_OLD, else the first of <name>_OLD_2,
    _OLD_3 ... that neither maps\\ nor maps\\custom_maps\\ has (any case); None past _999."""
    for k in range(1, 1000):
        candidate = f"{name}{OLD_SUFFIX}" + (f"_{k}" if k > 1 else "")
        if not any(os.path.lexists(os.path.join(target, place, candidate)) for place in ("maps", CUSTOM_MAPS)):
            return candidate
    return None


def move_whole_map(target, old, name, why):
    """Moves the folder `old` (maps\\<x>) as it is to maps\\custom_maps\\<name>, said in the log. True when moved. Its
    files keep their names: the custom maps page renames a map's files and paths after its folder at the game's next
    start (custom_maps.cpp bring_in_line), as for a folder a player renamed by hand."""
    dst = os.path.join(CUSTOM_MAPS, name)
    try:
        os.makedirs(os.path.join(target, CUSTOM_MAPS), exist_ok=True)
        os.rename(os.path.join(target, old), os.path.join(target, dst))
    except OSError as e:
        print(f"kept {old}{os.sep}: {why}, and it could not be moved to {dst}{os.sep} ({e.strerror or e}) - "
              f"close what has a file of it open and run the update again")
        return False
    print(f"{old}{os.sep}: {why} - moved whole to {dst}{os.sep}")
    return True


def move_old_maps(target, previous, written, allowed):
    """The old place maps\\<name>\\ of a map of SHIPPED_CUSTOM this build installed at maps\\custom_maps\\<name>\\
    (changes.md 665: up to v0.2.15-beta.4 Setup put them at maps\\<name>\\), and of a map no longer shipped
    (RETIRED_MAPS, changes.md 666). No folder of these names stays directly in maps\\:
    - a shipped map's old folder whose every file is ours - listed in the last install's record (`previous`) or byte
      for byte the file this build wrote at the new place - or a high score table goes; a high score table is copied
      to the new place first (when it has none or the same one);
    - one that holds anything of the player's (a file not ours, an edited one, another high score table, an empty
      folder of theirs) is moved whole, as it is, to maps\\custom_maps\\<NAME>_OLD\\ (_OLD_2 ... when taken;
      free_map_name): the player's map now, beside ours.
    The old POLIGON (maps\\sandbox\\) is not one of them: retire_old_maps has taken it away before.
    A link or junction is never moved nor followed: it stays, said in the log (as the game's maps_move.cpp does).
    `written`: the files this build wrote (normcased); `allowed(rel)`: clean_up's guards. Returns the removed paths,
    relative (a folder moved whole is not removed: nothing of it is lost)."""
    listed = {os.path.normcase(os.path.normpath(r)) for r in previous}
    maps = os.path.join(target, "maps")
    folders = {f.lower(): f for f in (os.listdir(maps) if os.path.isdir(maps) else [])}
    removed = []
    since = installed_at(target)
    for key, spelled in zip(SHIPPED_KEYS, SHIPPED_CUSTOM):
        name = folders.get(key)
        if not name or key in RETIRED_MAPS:   # maps\\sandbox\\ was POLIGON's, never SANDBOX's (retire_old_maps)
            continue
        old = os.path.join("maps", name)
        old_path = os.path.join(target, old)
        if os.path.islink(old_path) or os.path.isjunction(old_path):
            print(f"kept {old}{os.sep}: a link to another folder, never moved nor followed by an update")
            continue
        if not os.path.isdir(old_path) or not allowed(old):
            continue
        if not any(w.startswith(os.path.normcase(os.path.join(CUSTOM_MAPS, key)) + os.sep) for w in written):
            continue
        new = os.path.join(CUSTOM_MAPS, spelled)
        files, theirs, scores = [], [], []
        for directory, subdirs, names in os.walk(old_path):
            if not subdirs and not names and os.path.normcase(directory) != os.path.normcase(old_path):
                theirs.append(safe_relpath(directory, target) + os.sep)   # an empty folder of the player's
            for d in subdirs:
                if os.path.islink(os.path.join(directory, d)) or os.path.isjunction(os.path.join(directory, d)):
                    theirs.append(safe_relpath(os.path.join(directory, d), target) + os.sep)
            for f in names:
                rel = safe_relpath(os.path.join(directory, f), target)
                path = os.path.join(target, rel)
                at_new = os.path.join(target, new, os.path.relpath(rel, old))
                if os.path.islink(path) or not allowed(os.path.dirname(rel)):
                    theirs.append(rel)
                elif f.lower() in ("hiscores", "hiscores.txt"):
                    scores.append(rel)
                elif (os.path.normcase(os.path.normpath(rel)) in listed and not changed_since(path, since)) or (
                        os.path.isfile(at_new) and same_content(path, at_new)):
                    files.append(rel)
                else:
                    theirs.append(rel)
        for rel in scores:   # a high score table the new place has another one of: the player's
            dst = os.path.join(target, new, os.path.relpath(rel, old))
            if os.path.exists(dst) and not same_content(os.path.join(target, rel), dst):
                theirs.append(rel)
        if theirs:
            free = free_map_name(target, spelled)
            shown = ", ".join(os.path.relpath(t, old) for t in theirs[:4]) + (", ..." if len(theirs) > 4 else "")
            why = f"it had files of yours in it ({shown}); the game's map is at {new}{os.sep} now"
            if free:
                move_whole_map(target, old, free, why)
            else:
                print(f"kept {old}{os.sep}: {why}, and no free name for it in {CUSTOM_MAPS}{os.sep}")
            continue
        for rel in scores:   # the player's high scores: to the same map at the new place
            dst = os.path.join(target, new, os.path.relpath(rel, old))
            if not os.path.exists(dst) and os.path.isdir(os.path.dirname(dst)):
                shutil.copy2(os.path.join(target, rel), dst)
                print(f"copied {rel} -> {safe_relpath(dst, target)} (the map's new place)")
        try:
            for rel in files + scores:
                path = os.path.join(target, rel)
                os.chmod(path, stat.S_IWRITE | stat.S_IREAD)   # a read-only file too
                os.remove(path)
                removed.append(rel)
            # its subfolders, empty now, and the folder itself
            for directory, _, _ in sorted(os.walk(old_path), key=lambda w: -len(w[0])):
                if not os.listdir(directory):
                    os.chmod(directory, stat.S_IWRITE | stat.S_IREAD)
                    os.rmdir(directory)
        except OSError as e:
            print(f"kept part of {old}{os.sep}: {e.strerror or e} ({e.filename}) - run the update again once nothing "
                  f"has it open")
            continue
        print(f"removed {old}{os.sep} ({len(files)} files of ours{f', {len(scores)} high score tables' if scores else ''}"
              f" - the map is at {new}{os.sep} now)")
    return removed


# build(): (the target, when its last install was made - installed_at), read before this build writes its record.
# Setup builds into a work folder and cleans the install folder up after the commit, before it writes its record:
# sweep_pages reads the install folder's own then.
INSTALLED_AT = None
SET_ASIDE = os.path.join(LOGS, "set_aside")   # what an update takes out of maps\ and may not delete: logs\set_aside\<date>\


def installed_at(target):
    """The time the last install of `target` was made: its record's (Setup's OpenLocoland.json, else build.py's
    logs\\installed.tsv), None when it has neither. A page changed after it is the player's (sweep_pages)."""
    for rel in ("OpenLocoland.json", os.path.join(LOGS, "installed.tsv")):
        try:
            return os.path.getmtime(os.path.join(target, rel))
        except OSError:
            pass
    return None


PAGES_RECORD = os.path.join(LOGS, "pages.tsv")   # our pages' SHA-256 at the last install (write_pages, player_pages)


def pages_record(target):
    """{the merged file, normcased: {the SHA-256 of each of our pages in it}} of PAGES_RECORD in `target`; None
    without the file."""
    try:
        lines = open(os.path.join(target, PAGES_RECORD), encoding="utf-8").read().splitlines()
    except (OSError, UnicodeDecodeError):
        return None
    out = {}
    for line in lines:
        parts = line.split("\t")
        if len(parts) == 3:
            out.setdefault(os.path.normcase(parts[0]), set()).add(parts[2])
    return out


def player_pages(target, merged, ours, since, recorded):
    """Ours (the merged file's bytes, pages.py) with the player's pages of `target` in it, for an update: the pages of
    the merged file there that differ from ours and from every page of ours the last install wrote (`recorded`,
    pages_record; without it every page that differs counts as the player's), then the loose numbered page files of
    the family (as up to v0.2.15-beta.4, or one a player made) that differ from ours and were changed after the last
    install (`since`, installed_at) or are pages we do not have (menu999.txt). A loose page with a line like a page's
    name in brackets stays out (sweep_pages sets it aside). A file of the merged file's name that is not such a file
    (or a folder) is set aside first. Returns (the bytes, the lines to say)."""
    have = pages.split(ours)
    notes = []
    path = os.path.join(target, merged)
    theirs = None
    if os.path.isdir(path) or os.path.islink(path):
        set_aside(target, merged, "a folder of yours has the name of the game's file of pages")
    elif os.path.isfile(path):
        theirs = patch_text.read(path)
        if theirs != ours and not pages.split(theirs):
            set_aside(target, merged, "a file of yours has the name of the game's file of pages")
            theirs = None
    if theirs is not None and theirs != ours:
        known = (recorded or {}).get(os.path.normcase(merged)) if recorded is not None else None
        for name, page in pages.split(theirs).items():
            if page == pages.find(have, name):
                continue
            if known is not None and hashlib.sha256(page).hexdigest() in known:
                continue   # a page of ours of the last install: this version's goes in
            for n in [n for n in have if n.lower() == name.lower()]:
                del have[n]
            have[name] = page
            notes.append(f"{merged}: your edited page {name} kept")
    place = os.path.dirname(merged)
    for sub in ("", "editor_help"):
        folder = os.path.join(target, place, sub)
        for f in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
            rel = os.path.join(place, sub, f) if sub else os.path.join(place, f)
            family = pages.family_of(rel)
            full = os.path.join(target, rel)
            if not family or os.path.normcase(family[0]) != os.path.normcase(merged) or not os.path.isfile(full) \
                    or os.path.islink(full):
                continue
            mine = patch_text.read(full)
            now = pages.find(have, family[1])
            if mine == now:
                continue
            edited = since is None or os.path.getmtime(full) > since + 2
            if (now is not None and not edited) or any(pages.MARK.match(line) for line in mine.split(b"\n")):
                continue
            for n in [n for n in have if n.lower() == family[1].lower()]:
                del have[n]
            have[family[1]] = mine
            notes.append(f"{rel}: your edited page put into {merged}{shown_instead(target, merged, family[1])}")
    return pages.merge(have, os.path.basename(merged)), notes


def shown_instead(target, merged, page):
    """For a page of maps\\ put into `merged`: a few words for the log when packs have the same page - the game shows
    the page of the chosen language's pack, as every version did -, else an empty string. Only words: nothing is
    decided by it."""
    if os.path.normcase(os.path.dirname(merged)) != "maps":
        return ""
    lang = os.path.join(target, "lang")
    codes = []
    for code in sorted(os.listdir(lang)) if os.path.isdir(lang) else []:
        place = os.path.join(lang, code)
        packed = os.path.join(place, merged)
        has = os.path.isfile(packed) and pages.find(pages.split(patch_text.read(packed)), page) is not None
        has = has or any(os.path.isfile(os.path.join(place, "maps", sub, page)) for sub in ("", "editor_help"))
        if has:
            codes.append(code)
    if not codes:
        return ""
    return (f"; the game shows the page of the chosen language, lang\\<code>\\{merged} ({', '.join(codes)}) - "
            f"edit that file to change it")


def changed_since(path, since):
    """The file `path` was written after the install made at `since` (installed_at; None: unknown, so not): a file
    of the record the player changed."""
    try:
        return since is not None and os.path.getmtime(path) > since + 2
    except OSError:
        return False


GROUND_NVID = 1024             # the ground object's record in a map's OBJ chunk (LocoFix editor_newmap.cpp)
OBJ_IMAGE_AFTER_NAME = 0x26c   # its picture's file name, after the object's name
CHUNK_FLAGS = 0x80000000


def read_res(data, kind):
    """The chunks of a RES file of `kind` (b"MAP "): [(id, [records])], None when it is not one (editor_newmap.cpp
    read_res, the same reading)."""
    u32 = lambda at: int.from_bytes(data[at:at + 4], "little")
    if len(data) < 12 or data[:4] != b"RES " or data[8:12] != kind:
        return None
    chunks, pos = [], 12
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], u32(pos + 4)
        end = pos + 8 + size
        if end > len(data):
            return None
        flags = u32(pos + 8)
        count, at = (u32(pos + 16), pos + 20) if flags & CHUNK_FLAGS else (flags, pos + 12)
        records = []
        for _ in range(count):
            n = u32(at)
            if at + 4 + n > end:
                return None
            records.append(data[at + 4:at + 4 + n])
            at += 4 + n
        chunks.append((cid, records))
        pos = end + (size & 1)
    return chunks


def write_res(kind, chunks):
    """The bytes of a RES file of `kind` (editor_newmap.cpp write_res, the same writing)."""
    p32 = lambda v: int(v).to_bytes(4, "little")
    body, unpadded = b"", 4
    for i, (cid, records) in enumerate(chunks):
        payload = p32(CHUNK_FLAGS) + p32(0) + p32(len(records)) + b"".join(p32(len(r)) + r for r in records)
        body += cid + p32(len(payload)) + payload
        unpadded += 8 + len(payload)
        if len(payload) & 1 and i + 1 < len(chunks):
            body += b"\0"
    return b"RES " + p32(unpadded) + kind + body


def map_ground(data):
    """The picture a map's bytes name as its ground (b"" when none), as the map holds it."""
    for cid, records in read_res(data, b"MAP ") or []:
        if cid == b"OBJ ":
            for r in records:
                if int.from_bytes(r[:4], "little") == GROUND_NVID:
                    name_end = r.find(b"\0", 4)
                    start = name_end + 1 + OBJ_IMAGE_AFTER_NAME if name_end >= 0 else -1
                    if start < 0 or start >= len(r):
                        return b""
                    end = r.find(b"\0", start)
                    return r[start:end if end >= 0 else len(r)]
    return b""


def with_ground(data, image):
    """A map's bytes with its ground's picture name replaced by `image` (bytes) and nothing else changed: the name's
    bytes, the record's length, its chunk's size and the file's size field (and a chunk's pad byte when the size's
    parity changes); checked by reading the result back. None when there is no ground record to change."""
    u32 = lambda at: int.from_bytes(data[at:at + 4], "little")
    if read_res(data, b"MAP ") is None:
        return None
    pos, chunks = 12, []
    while pos + 8 <= len(data):
        size = u32(pos + 4)
        chunks.append((pos, size))
        pos = pos + 8 + size + (size & 1)
    for k, (cpos, size) in enumerate(chunks):
        if data[cpos:cpos + 4] != b"OBJ ":
            continue
        flags = u32(cpos + 8)
        count, at = (u32(cpos + 16), cpos + 20) if flags & CHUNK_FLAGS else (flags, cpos + 12)
        for _ in range(count):
            n = u32(at)
            r = data[at + 4:at + 4 + n]
            if int.from_bytes(r[:4], "little") == GROUND_NVID:
                name_end = r.find(b"\0", 4)
                start = name_end + 1 + OBJ_IMAGE_AFTER_NAME if name_end >= 0 else -1
                if start < 0 or start >= len(r):
                    return None
                end = r.find(b"\0", start)
                end = end if end >= 0 else len(r)
                delta = len(image) - (end - start)
                p32 = lambda v: int(v).to_bytes(4, "little")
                out = bytearray(data[:at + 4 + start] + image + data[at + 4 + end:])
                out[at:at + 4] = p32(n + delta)
                out[cpos + 4:cpos + 8] = p32(size + delta)
                out[4:8] = p32(u32(4) + delta)
                last = k == len(chunks) - 1
                if not last and (size & 1) != ((size + delta) & 1):
                    after = cpos + 8 + size + delta
                    if size & 1:
                        del out[after]           # the old pad byte
                    else:
                        out[after:after] = b"\0"   # a pad byte now
                out = bytes(out)
                old_chunks, new_chunks = read_res(data, b"MAP "), read_res(out, b"MAP ")
                if new_chunks is None or map_ground(out) != image or len(old_chunks) != len(new_chunks):
                    return None
                for (oc, orecs), (nc, nrecs) in zip(old_chunks, new_chunks):
                    if oc != nc or len(orecs) != len(nrecs) or any(
                            x != y for x, y in zip(orecs, nrecs) if int.from_bytes(x[:4], "little") != GROUND_NVID):
                        return None
                return out
            at += 4 + n
    return None


def game_path_of(image):
    """A picture's path as a map holds it (bytes, a game path or a full one) as a game path, lower case: maps\\..."""
    text = image.decode("latin-1").replace("/", "\\").lower()
    at = text.find("\\maps\\")
    return text[at + 1:] if at >= 0 and not text.startswith("maps\\") else text


class GroundNotKept(Exception):
    """A player's map whose ground is in a folder an update takes away could not get a copy of its own: the update
    stops before it changes anything (Setup: "Installation failed", the game as it was)."""


def keep_grounds(target, folders):
    """Before the folders `folders` (relative, POLIGON's or the test builds' map's) go or change hands: every other map
    under maps\\ (custom_maps\\, the campaigns, the root) whose ground is a picture in one of them gets that picture
    as its own file beside it - <map>.vid, or <map>_poligon.vid when <map>.vid is another picture - and its ground
    record names that file; of the map's bytes only the picture's name and the lengths that hold it change
    (with_ground). The game does the same before it deletes or renames a map (custom_maps.cpp
    custom_maps_keep_grounds). Said in install.log, a line a map. A copy or a write that fails raises GroundNotKept:
    no map is ever left without its ground."""
    gone = {}
    for rel in folders:
        name = os.path.basename(rel).lower()
        gone.setdefault(f"maps\\{name}\\", []).append(os.path.join(target, rel))
    skip = {os.path.normcase(os.path.join(target, rel)) for rel in folders}
    maps = os.path.join(target, "maps")
    for directory, subdirs, files in os.walk(maps):
        subdirs[:] = [d for d in subdirs if os.path.normcase(os.path.join(directory, d)) not in skip
                      and not os.path.islink(os.path.join(directory, d)) and not os.path.isjunction(os.path.join(directory, d))]
        for f in sorted(files):
            if not f.lower().endswith(".map"):
                continue
            map_path = os.path.join(directory, f)
            try:
                data = open(map_path, "rb").read()
            except OSError:
                continue
            image = game_path_of(map_ground(data))
            prefix = next((k for k in gone if image.startswith(k)), None)
            if not prefix:
                continue
            source = next((os.path.join(place, image[len(prefix):]) for place in gone[prefix]
                           if os.path.isfile(os.path.join(place, image[len(prefix):]))), None)
            rel_map = safe_relpath(map_path, target)
            if not source:
                continue   # the picture is not in the folder that goes: nothing of the map changes
            stem = os.path.splitext(f)[0]
            own, k = None, 0
            while own is None:
                candidate = f"{stem}.vid" if k == 0 else f"{stem}_poligon.vid" if k == 1 else f"{stem}_poligon_{k}.vid"
                path = os.path.join(directory, candidate)
                if not os.path.exists(path) or same_content(path, source):
                    own = candidate
                k += 1
            folder_rel = safe_relpath(directory, target)
            parts = folder_rel.split(os.sep)
            if len(parts) == 3 and parts[1].lower() == "custom_maps":
                parts = [parts[0], parts[2]]   # a map's address: maps\\<name>\\, wherever its folder lies (maps_place)
            new_image = "\\".join(parts + [own]).encode("latin-1", "replace")
            new = with_ground(data, new_image)
            if new is None:
                raise GroundNotKept(f"{rel_map}: its ground is {image}, which goes, and the map's ground record could "
                                    f"not be changed - nothing was changed")
            temp = map_path + f".ground-{os.getpid()}"
            try:
                if not os.path.exists(os.path.join(directory, own)):
                    shutil.copy2(source, os.path.join(directory, own))
                with open(temp, "wb") as out:
                    out.write(new)
                os.replace(temp, map_path)
            except OSError as e:
                try:
                    os.remove(temp)
                except OSError:
                    pass
                raise GroundNotKept(f"{rel_map}: its ground is {image}, which goes with an old map, and a copy of its "
                                    f"own could not be made ({e.strerror or e}) - nothing was changed; make the map's "
                                    f"folder writable or free some space and run the update again") from None
            size = os.path.getsize(os.path.join(directory, own)) / 1048576
            print(f"{rel_map}: its ground was {image}, which goes - copied beside it as {own} ({size:.1f} MB); the map "
                  f"now names {new_image.decode('latin-1')} (only that name changed in it)")


POLIGON_MARK = b"SANDBOX_DRIVE_TEST"   # in the script of every POLIGON released (0.1 to v0.2.15-beta.4), never in SANDBOX's
TRYOUT_MARK = b"tryout_map.py"         # in the script of every version of the try-out map (its generator's name)


def tryout_copy(path):
    """A folder named ironford is the test builds' try-out map (taken away as POLIGON is) when a script in it carries
    TRYOUT_MARK; else it is a map of the player's of that name, left as it is."""
    for f in os.listdir(path):
        if f.lower().endswith(".lgc") and os.path.isfile(os.path.join(path, f)):
            try:
                if TRYOUT_MARK in open(os.path.join(path, f), "rb").read():
                    return True
            except OSError:
                pass
    return False


def shipped_texts(target, rel):
    """The last install's record lists a file in the folder `rel` (texts a version of ours put there)."""
    try:
        listed = json.load(open(os.path.join(target, "OpenLocoland.json"), encoding="utf-8")).get("files", [])
    except (OSError, ValueError, AttributeError):
        return False
    key = os.path.normcase(os.path.normpath(rel)) + os.sep
    return any(os.path.normcase(os.path.normpath(f)).startswith(key) for f in listed)


def poligon_folder(path, place):
    """A folder named sandbox (any case) is POLIGON's by its content: a script (.lgc) in it carrying POLIGON_MARK. A
    script without it is the new SANDBOX or a player's map of that name - never POLIGON. With no script at all, the
    place decides: maps\\sandbox\\ directly in maps\\ is POLIGON's old place (no version put SANDBOX there), one in
    custom_maps\\ is not taken for POLIGON (move_players_shipped_names keeps what of it is not ours)."""
    scripts = [f for f in os.listdir(path) if f.lower().endswith(".lgc") and os.path.isfile(os.path.join(path, f))]
    for f in scripts:
        try:
            if POLIGON_MARK in open(os.path.join(path, f), "rb").read():
                return True
        except OSError:
            pass
    return not scripts and place == "maps"


def retire_old_maps(target):
    """The maps an update takes away (RETIRED_MAPS): their folders maps\\<name>\\ and maps\\custom_maps\\<name>\\ and
    their texts lang\\<code>\\maps\\<name>\\. A sandbox folder is POLIGON's only by its content (poligon_folder): the
    new SANDBOX, changed or not, is never taken away here; a pack's sandbox texts are POLIGON's unless the install has
    the new SANDBOX.
    A file is ours when the last install's record lists it and it has not changed since, or when it is one of the
    files a version of ours put there (by name) and has not changed since the last install; a high score table the
    game wrote, a file of another name, a changed one, an empty folder or a link inside are the player's. A folder
    with nothing of the player's goes; one with anything of theirs is kept whole as their map, moved to
    maps\\custom_maps\\<name>_OLD\\ (free_map_name; its files are renamed after the folder by the game's custom maps
    page at its next start). A pack's text the player changed is set aside (logs\\set_aside). Before any of it, the
    maps whose ground is a picture in the folder get their own copy (keep_grounds). Never through a link."""
    try:
        previous = json.load(open(os.path.join(target, "OpenLocoland.json"), encoding="utf-8")).get("files", [])
    except (OSError, ValueError, AttributeError):
        previous = []
    listed = {os.path.normcase(os.path.normpath(r)) for r in previous}
    since = installed_at(target)

    def this_build(rel):   # a file this very build wrote (a build straight into a folder writes the packs first)
        return os.path.normcase(os.path.abspath(os.path.join(target, rel))) in WRITTEN

    def ours(rel, names):
        path = os.path.join(target, rel)
        if os.path.islink(path) or changed_since(path, since):
            return False
        return os.path.normcase(os.path.normpath(rel)) in listed or os.path.basename(rel).lower() in names

    found = {}   # key: (its folders that go, the new SANDBOX here, a player's maps\sandbox\ that is not POLIGON)
    for key in RETIRED_MAPS:
        folders, new_here, players = [], False, []
        for place in ("maps", CUSTOM_MAPS):
            root = os.path.join(target, place)
            for f in sorted(os.listdir(root)) if os.path.isdir(root) else []:
                if f.lower() == key and os.path.isdir(os.path.join(root, f)):
                    rel = os.path.join(place, f)
                    path = os.path.join(root, f)
                    if key == "sandbox" and not poligon_folder(path, place):
                        if place == CUSTOM_MAPS:
                            new_here = True   # the new SANDBOX or a player's map of the name: not POLIGON
                        elif not (os.path.islink(path) or os.path.isjunction(path)):
                            players.append(rel)
                        continue
                    if key == "ironford" and not tryout_copy(path):
                        continue   # a map of the player's named so: theirs, as it is
                    if any(this_build(safe_relpath(os.path.join(d, x), target)) for d, _, xs in os.walk(path) for x in xs):
                        new_here = True   # written by this build: the new SANDBOX
                        continue
                    folders.append(rel)
        found[key] = (folders, new_here, players)
    # the players' maps on a ground that goes get their own copy first: when one cannot, nothing has changed yet
    keep_grounds(target, [rel for folders, _, _ in found.values() for rel in folders
                          if not (os.path.islink(os.path.join(target, rel)) or os.path.isjunction(os.path.join(target, rel)))])
    for key, (kept_as, names) in RETIRED_MAPS.items():
        folders, new_here, players = found[key]
        for rel in players:   # a map of the player's at maps\sandbox\ (not POLIGON): kept beside the new SANDBOX
            free = free_map_name(target, "SANDBOX")
            why = "a map of yours had the name of a map of the game"
            if free:
                move_whole_map(target, rel, free, why)
            else:
                print(f"kept {rel}{os.sep}: {why}, and no free name for it")
        for rel in folders:
            path = os.path.join(target, rel)
            if os.path.islink(path) or os.path.isjunction(path):
                print(f"kept {rel}{os.sep}: a link to another folder, never moved nor followed by an update")
                continue
            files, theirs = [], []
            for directory, subdirs, entries in os.walk(path):
                if not subdirs and not entries and os.path.normcase(directory) != os.path.normcase(path):
                    theirs.append(safe_relpath(directory, target) + os.sep)
                for d in subdirs:
                    if os.path.islink(os.path.join(directory, d)) or os.path.isjunction(os.path.join(directory, d)):
                        theirs.append(safe_relpath(os.path.join(directory, d), target) + os.sep)
                for f in entries:
                    r = safe_relpath(os.path.join(directory, f), target)
                    (files if os.path.dirname(r).lower() == rel.lower() and ours(r, names) else theirs).append(r)
            if theirs:
                free = free_map_name(target, kept_as)
                shown = ", ".join(os.path.relpath(t, rel) for t in theirs[:4]) + (", ..." if len(theirs) > 4 else "")
                why = f"a map OpenLocoland no longer ships, with changes of yours ({shown})"
                if free:
                    move_whole_map(target, rel, free, why)
                else:
                    print(f"kept {rel}{os.sep}: {why}, and no free name for it")
                continue
            try:
                for r in files:
                    os.chmod(os.path.join(target, r), stat.S_IWRITE | stat.S_IREAD)
                    os.remove(os.path.join(target, r))
                os.chmod(path, stat.S_IWRITE | stat.S_IREAD)
                os.rmdir(path)
            except OSError as e:
                print(f"kept part of {rel}{os.sep}: {e.strerror or e} ({e.filename}) - run the update again once "
                      f"nothing has it open")
                continue
            print(f"removed {rel}{os.sep} (a map OpenLocoland no longer ships, {len(files)} file{'s' * (len(files) != 1)} of ours)")
        lang = os.path.join(target, "lang")
        for code in sorted(os.listdir(lang)) if os.path.isdir(lang) else []:
            root = os.path.join(lang, code, "maps")
            for f in sorted(os.listdir(root)) if os.path.isdir(root) else []:
                rel = os.path.join("lang", code, "maps", f)
                if f.lower() != key or not os.path.isdir(os.path.join(target, rel)) or os.path.islink(os.path.join(target, rel)):
                    continue
                if key == "ironford" and not folders and not shipped_texts(target, rel):
                    continue   # no try-out map of ours here: a pack's texts of a player's map of the name
                # whose texts they are: the new SANDBOX's when the install has it (ours of them stay, the update
                # writes them), else POLIGON's (ours of them go); a text the player changed is set aside either way -
                # the update writes the pack's own over it
                gone, aside = 0, 0
                for directory, _, entries in os.walk(os.path.join(target, rel), topdown=False):
                    for e in entries:
                        r = safe_relpath(os.path.join(directory, e), target)
                        if this_build(r):
                            continue   # the new SANDBOX's text, written by this build
                        if ours(r, names):
                            if not (key == "sandbox" and new_here):
                                os.chmod(os.path.join(target, r), stat.S_IWRITE | stat.S_IREAD)
                                os.remove(os.path.join(target, r))
                                gone += 1
                        else:
                            set_aside(target, r, "a text of the map in a language pack, changed by you; the update "
                                                 "writes the pack's own" if key == "sandbox" and new_here else
                                                 "a text of a map OpenLocoland no longer ships, changed by you")
                            aside += 1
                    if not os.listdir(directory):
                        os.rmdir(directory)
                if gone:
                    print(f"removed {rel}{os.sep} (the texts of a map OpenLocoland no longer ships, {gone} file{'s' * (gone != 1)} of ours)")


def match_case(target):
    """Our maps (SHIPPED_CUSTOM) spelled as we spell them on disk: their folders in maps\\custom_maps\\ and in each pack's
    lang\\<code>\\maps\\, and the files in them named after the map (permafrost.map -> PERMAFROST.map), where an older
    spelling differs only in case - Windows keeps a name's old case when a file is written over or into it -,
    through a name of its own in between. Only these names are touched; each folder renamed is said."""
    spelled = dict(zip(SHIPPED_KEYS, SHIPPED_CUSTOM))
    lang = os.path.join(target, "lang")
    parents = [os.path.join(target, CUSTOM_MAPS)] + [os.path.join(lang, c, "maps") for c in
                                                     (sorted(os.listdir(lang)) if os.path.isdir(lang) else [])]

    def rename(parent, found, want):
        old = os.path.join(parent, found)
        between = os.path.join(parent, f"{want}.case-{os.getpid()}")
        try:
            os.rename(old, between)
            os.rename(between, os.path.join(parent, want))
            return True
        except OSError as e:
            if os.path.exists(between) and not os.path.exists(old):
                os.rename(between, old)
            print(f"kept {safe_relpath(old, target)} as it is spelled: {e.strerror or e}")
            return False

    for parent in parents:
        for found in sorted(os.listdir(parent)) if os.path.isdir(parent) else []:
            want = spelled.get(found.lower())
            folder = os.path.join(parent, found)
            if not want or not os.path.isdir(folder) or os.path.islink(folder) or os.path.isjunction(folder):
                continue
            if found != want:
                if not rename(parent, found, want):
                    continue
                print(f"{safe_relpath(folder, target)}{os.sep} -> {want}{os.sep} (the game's maps are written in capitals)")
                folder = os.path.join(parent, want)
            for f in sorted(os.listdir(folder)):
                stem, ext = os.path.splitext(f)
                if stem.lower() == want.lower() and stem != want and os.path.isfile(os.path.join(folder, f)):
                    rename(folder, f, want + ext)


def move_players_shipped_names(staged, target):
    """Setup's update (merge_player_lists): a folder maps\\custom_maps\\<name>\\ of a map of SHIPPED_CUSTOM in the
    install folder `target` that holds a file neither of the last install's record nor equal to the one the build put
    in `staged` (a player's own map of that name: before changes.md 665 no version of ours put one there) is moved
    whole to maps\\custom_maps\\<NAME>_OLD\\ (free_map_name) before ours goes in, so nothing of it is written over. A
    high score table stays (the update never writes one)."""
    try:
        previous = json.load(open(os.path.join(target, "OpenLocoland.json"), encoding="utf-8")).get("files", [])
    except (OSError, ValueError, AttributeError):
        previous = []
    listed = {os.path.normcase(os.path.normpath(r)) for r in previous}
    since = installed_at(target)
    for key in SHIPPED_CUSTOM:
        rel = os.path.join(CUSTOM_MAPS, key)
        folder = os.path.join(target, rel)
        if key.lower() in RETIRED_MAPS and os.path.isdir(folder) and poligon_folder(folder, CUSTOM_MAPS):
            continue   # POLIGON's custom_maps\\sandbox\\ that retire_old_maps could not take away: left as it is
        if not os.path.isdir(os.path.join(staged, rel)) or not os.path.isdir(folder) or os.path.islink(folder) \
                or os.path.isjunction(folder):
            continue
        theirs = []
        for directory, subdirs, names in os.walk(folder):
            for f in names:
                path = os.path.join(directory, f)
                inner = os.path.relpath(path, target)
                ours = os.path.join(staged, inner)
                if f.lower() in ("hiscores", "hiscores.txt") or (os.path.isfile(ours) and same_content(path, ours)) or (
                        os.path.normcase(inner) in listed and not changed_since(path, since)):
                    continue
                theirs.append(os.path.relpath(path, folder))
        if not theirs:
            continue
        free = free_map_name(target, key)
        shown = ", ".join(theirs[:4]) + (", ..." if len(theirs) > 4 else "")
        why = f"a copy of a map of the game with changes of yours ({shown})"
        if free:
            move_whole_map(target, rel, free, why)
        else:
            print(f"kept {rel}{os.sep}: {why}, and no free name for it")


def merge_player_pages(staged, target):
    """Setup's update (merge_player_lists): each merged file of pages the build put in `staged` with the player's
    pages of the install folder `target` in it (player_pages), before the files that differ are put in."""
    recorded, since = pages_record(target), installed_at(target)
    for directory, _, files in os.walk(staged):
        for f in files:
            rel = os.path.relpath(os.path.join(directory, f), staged)
            if os.path.basename(rel).lower() not in {m.lower() for m, _ in pages.FAMILIES} or \
                    os.path.normcase(rel).split(os.sep)[0] not in ("maps", "lang"):
                continue
            ours = patch_text.read(os.path.join(staged, rel))
            merged, notes = player_pages(target, rel, ours, since, recorded)
            for line in notes:
                print(line)
            if merged != ours:
                patch_text.write_if_changed(os.path.join(staged, rel), merged)


def write_pages(target):
    """The pages build() collected (PAGES), one file a family (pages.py), with the player's pages of an earlier
    install of `target` in it (player_pages; Setup's work folder has none, its update does it in
    merge_player_pages), and PAGES_RECORD; collecting off. Returns the files written."""
    global PAGES
    collected, PAGES = PAGES or {}, None
    recorded = pages_record(target)
    since = INSTALLED_AT[1] if INSTALLED_AT and INSTALLED_AT[0] == os.path.normcase(os.path.abspath(target)) else None
    written = 0
    record = []
    for merged in sorted(collected):
        ours = pages.merge(collected[merged], os.path.basename(merged))
        data, notes = player_pages(target, merged, ours, since, recorded)
        for line in notes:
            print(line)
        written += write(os.path.join(target, merged), data)
        record += [f"{merged}\t{name}\t{hashlib.sha256(page).hexdigest()}"
                   for name, page in sorted(collected[merged].items(), key=lambda kv: pages.page_key(kv[0]))]
        print(f"{merged}: {len(collected[merged])} pages in one file")
    if collected:
        written += write(os.path.join(target, PAGES_RECORD), ("\n".join(record) + "\n").encode("utf-8"))
    return written


def set_aside(target, rel, why):
    """Moves the file `rel` of the target into logs\\set_aside\\<date>\\<rel> (a name taken: _2, _3 ...) and says it.
    Returns its new place, relative, or None when it could not be moved."""
    import time
    base = os.path.join(SET_ASIDE, time.strftime("%Y-%m-%d"), rel)
    dst, n = base, 1
    while os.path.exists(os.path.join(target, dst)):
        n += 1
        stem, ext = os.path.splitext(base)
        dst = f"{stem}_{n}{ext}"
    try:
        os.makedirs(os.path.dirname(os.path.join(target, dst)), exist_ok=True)
        os.replace(os.path.join(target, rel), os.path.join(target, dst))
    except OSError as e:
        print(f"kept {rel}: {why}, and it could not be moved to {SET_ASIDE}{os.sep} ({e})")
        return None
    print(f"moved {rel} to {dst} ({why})")
    return dst


def sweep_pages(target, written, allowed):
    """The numbered page files of before the merge (pages.py; up to v0.2.15-beta.5's merge each page was a file of
    its own) in maps\\, maps\\editor_help\\ and every pack's lang\\<code>\\maps\\, where this build wrote the family's
    merged file: none stays. A page the same as the merged file's, or of an earlier version (not changed since the
    last install, INSTALLED_AT), is removed; a page changed since (the player's edit) goes into the merged file as
    that page, in place of ours, and the loose file is removed; one that cannot go in (a line like a page's name in
    brackets) is moved to logs\\set_aside\\<date>\\. With no record of an earlier install every page that differs
    counts as the player's. Also maps\\custom.lst.bak, which no version of ours wrote: set aside. Each step is said
    (install.log). Returns the removed paths, relative."""
    removed = []
    root = os.path.normcase(os.path.abspath(target))
    since = INSTALLED_AT[1] if INSTALLED_AT and INSTALLED_AT[0] == root else installed_at(target)
    merging = os.path.normcase(os.path.join("maps", "menu.txt")) in written   # this build put the pages together
    lang = os.path.join(target, "lang")
    places = ["maps"] + [os.path.join("lang", c, "maps") for c in (sorted(os.listdir(lang)) if os.path.isdir(lang) else [])]
    for place in places:
        found = {}
        for sub in ("", "editor_help"):
            folder = os.path.join(target, place, sub)
            for f in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
                rel = os.path.join(place, sub, f) if sub else os.path.join(place, f)
                family = pages.family_of(rel)
                if family and os.path.isfile(os.path.join(target, rel)) and not os.path.islink(os.path.join(target, rel)):
                    found.setdefault(family[0], []).append((rel, family[1]))
        for merged, files in sorted(found.items()):
            merged_path = os.path.join(target, merged)
            foreign = False
            if os.path.normcase(merged) not in written or not os.path.isfile(merged_path):
                # a pack of a language we do not ship (the player's own): its pages put together as ours are, so the
                # game reads them the same way; else (a game installed as it is, no LocoFix) the files stay
                if place == "maps" or not merging or os.path.isdir(merged_path) or not allowed(merged):
                    continue
                foreign = True
            have = pages.split(patch_text.read(merged_path)) if os.path.isfile(merged_path) else {}
            put, gone = [], []
            for rel, page in files:
                if not allowed(rel):
                    continue
                path = os.path.join(target, rel)
                mine = patch_text.read(path)
                ours = pages.find(have, page)
                edited = foreign or since is None or os.path.getmtime(path) > since + 2
                if mine == ours or (not edited and ours is not None):
                    why = (f"the same page is in {merged}" if mine == ours else
                           f"a page of an earlier version, {merged} has this version's" if ours is not None else
                           "a page of an earlier version")
                elif any(pages.MARK.match(line) for line in mine.split(b"\n")):
                    if set_aside(target, rel, f"your edited page has a line like a page's name in brackets, so it "
                                              f"cannot go into {merged}"):
                        removed.append(rel)
                    continue
                else:
                    for name in list(have):
                        if name.lower() == page.lower():
                            del have[name]
                    have[page] = mine
                    put.append(page)
                    why = f"your edited page was put into {merged}{shown_instead(target, merged, page)}"
                os.chmod(path, stat.S_IWRITE | stat.S_IREAD)
                os.remove(path)
                removed.append(rel)
                if why.startswith("your"):
                    print(f"{rel}: {why}")
                else:
                    gone.append(os.path.relpath(rel, place))
            if gone:   # one line a file: the pages of ours (or of an earlier version of ours) that were files
                print(f"{merged}: the game's pages are in this one file now - removed {len(gone)} page files of "
                      f"before from {place}{os.sep} ({', '.join(gone)})")
            if put:
                patch_text.write_if_changed(merged_path, pages.merge(have, os.path.basename(merged)))
        help_dir = os.path.join(target, place, "editor_help")   # the help pages' folder of before, empty now
        if os.path.isdir(help_dir) and not os.listdir(help_dir) and allowed(os.path.join(place, "editor_help")):
            os.rmdir(help_dir)
    bak = os.path.join("maps", "custom.lst.bak")
    if os.path.isfile(os.path.join(target, bak)) and allowed(bak):
        set_aside(target, bak, "a copy of the custom maps page's list that no version of OpenLocoland wrote")
    return removed


def move_old_lists(target, allowed):
    """The lists of OLD_LISTS at their place up to v0.2.15-beta.4, once the new place has them: maps\\pvp.lst when
    every map of its lines (but a line of ours, a title we gave the map) is in maps\\custom_maps\\pvp.lst (merge_player_lists / copy_list carried the player's lines
    over before), maps\\custom.lst always (the game writes the new one at the custom maps page). Returns the removed
    paths, relative."""
    removed = []
    for old, new in OLD_LISTS.items():
        old_path, new_path = os.path.join(target, old), os.path.join(target, new)
        if not os.path.isfile(old_path) or os.path.islink(old_path):
            continue
        real = os.path.normcase(os.path.realpath(old_path))
        if not real.startswith(os.path.normcase(os.path.realpath(target)) + os.sep):
            continue
        if os.path.normcase(new) in PLAYER_LISTS_NC:
            have = {list_map(line) for line in patch_text.read(new_path).replace(b"\r\n", b"\n").split(b"\n")} \
                if os.path.isfile(new_path) else set()
            titles = PLAYER_LISTS_NC[os.path.normcase(new)]["titles"]
            mine = {list_map(line) for line in patch_text.read(old_path).replace(b"\r\n", b"\n").split(b"\n")
                    if list_map(line) is not None and list_title(line) not in titles.get(list_map(line), ())}
            if not os.path.isfile(new_path) or not mine <= have:
                print(f"kept {old}: not every map of its lines is in {new}")
                continue
            why = f"its lines are in {new} now"
        else:
            why = f"the list is {new} now, written by the game"
        os.chmod(old_path, stat.S_IWRITE | stat.S_IREAD)
        os.remove(old_path)
        removed.append(old)
        print(f"removed {old} ({why})")
    return removed


def same_content(a, b):
    """True when the two files have the same bytes (read anew each time: filecmp keeps what it once
    found for a size and date, and a file rewritten with both kept would be taken for the old one)."""
    with open(a, "rb") as fa, open(b, "rb") as fb:
        while True:
            x, y = fa.read(1 << 20), fb.read(1 << 20)
            if x != y:
                return False
            if not x:
                return True


def copy(src, dst, counter):
    """Copies `src` to `dst` unless it is there already with the same content (Setup unpacks the
    repository's files anew at every start, with new dates). The same size and date are not
    enough: a file of another build with both the same (a folder filled again from a copy that
    kept the dates) stayed the old one."""
    if collected_page(dst, lambda: open(src, "rb").read()):
        return
    if os.path.exists(dst):
        if os.path.getsize(src) == os.path.getsize(dst) and same_content(src, dst):
            wrote(dst)
            return
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copy2(src, dst)
    wrote(dst)
    counter[0] += 1


def list_map(line):
    """The map of a list's line "<map> = <title>" (bytes), as a key: lower case, backslashes, no spaces around; None
    for a comment (;), an empty line or a line without "=". A byte order mark before it is not part of it."""
    text = line.strip()
    if text.startswith(b"\xef\xbb\xbf"):
        text = text[3:].strip()
    if not text or text.startswith(b";") or b"=" not in text:
        return None
    return text.split(b"=", 1)[0].strip().replace(b"/", b"\\").lower()


def list_title(line):
    return line.split(b"=", 1)[1].strip()


def merge_player_list(ours, theirs, shipped=(), titles=None):
    """The list an update writes (PLAYER_LISTS) when the player's folder has `theirs` (bytes, None for none): ours as
    we ship it - its comments, its maps in its order -, a line of ours with the title the player gave that map
    instead (a title we never shipped for it), then every line of theirs whose map is not among ours, in their order.
    A file never changed (equal to ours or to a version we shipped) is simply replaced. Their line ends are kept
    (CRLF or LF, a last line with or without one); the bytes are not decoded, so any code page stays as it is."""
    if theirs is not None and theirs.startswith(b"\xef\xbb\xbf"):
        theirs = theirs[3:]   # a byte order mark an editor put first: the game's lists have none
    if theirs is None or theirs == ours or hashlib.sha256(theirs).hexdigest() in shipped:
        return ours
    titles = titles or {}
    eol = b"\r\n" if b"\r\n" in theirs else b"\n" if b"\n" in theirs else b"\r\n"
    their_lines = theirs.replace(b"\r\n", b"\n").split(b"\n")
    last_eol = their_lines[-1] == b""
    if last_eol:
        their_lines.pop()
    our_lines = ours.replace(b"\r\n", b"\n").split(b"\n")
    if our_lines and our_lines[-1] == b"":
        our_lines.pop()
    their_line = {}
    for line in their_lines:
        key = list_map(line)
        if key is not None and key not in their_line:
            their_line[key] = line
    out, ours_maps = [], set()
    for line in our_lines:
        key = list_map(line)
        if key is not None:
            ours_maps.add(key)
            mine = their_line.get(key)
            if mine is not None and list_title(mine) != list_title(line) and list_title(mine) and \
                    list_title(mine) not in titles.get(key, ()):
                # their title, our map's path as we spell it (maps\PERMAFROST\..., where theirs may have an older case)
                line = line.split(b"=", 1)[0].rstrip() + b" = " + list_title(mine)
        out.append(line)
    added = set()
    for line in their_lines:
        key = list_map(line)
        if key is not None and key not in ours_maps and list_title(line) in titles.get(key, ()):
            continue   # a line of ours for a map we no longer list (POLIGON, changes.md 666): ours, not theirs
        if key in RETIRED_LINES:
            continue   # POLIGON's path, SANDBOX's now (any case): never a match map, whatever its title
        if key is not None and key not in ours_maps and key not in added:
            added.add(key)
            out.append(line)
    return eol.join(out) + (eol if last_eol else b"")


def old_list(dst, rel):
    """The same list at its place up to v0.2.15-beta.4 (OLD_LISTS: maps\\pvp.lst for maps\\custom_maps\\pvp.lst) in
    the install folder of `dst`, or None."""
    for old, new in OLD_LISTS.items():
        if os.path.normcase(new) == os.path.normcase(rel):
            root = dst[:len(dst) - len(rel)] if os.path.normcase(dst).endswith(os.path.normcase(rel)) else None
            path = os.path.join(root, old) if root else None
            if path and os.path.isfile(path):
                return path
    return None


def player_list(dst, rel, known):
    """The player's list for `dst` (bytes, None for none): the file there, and the one at the old place (old_list) -
    its lines after the new file's, a map once (the new file's line first). A list still one of the versions we
    shipped adds nothing."""
    theirs = patch_text.read(dst) if os.path.isfile(dst) else None
    old = old_list(dst, rel)
    if old is None:
        return theirs
    before = patch_text.read(old)
    if before.startswith(b"\xef\xbb\xbf"):
        before = before[3:]   # a byte order mark an editor put first
    if hashlib.sha256(before).hexdigest() in known["shipped"]:
        return theirs
    if theirs is None or hashlib.sha256(theirs).hexdigest() in known["shipped"]:
        print(f"{rel}: the lines of {safe_relpath(old, dst[:len(dst) - len(rel)])} carried over (its place up to "
              f"v0.2.15-beta.4)")
        return before
    eol = b"\r\n" if b"\r\n" in theirs else b"\n"
    have = {list_map(line) for line in theirs.replace(b"\r\n", b"\n").split(b"\n")}
    extra = [line for line in before.replace(b"\r\n", b"\n").split(b"\n") if list_map(line) not in have | {None}
             and list_title(line) not in known["titles"].get(list_map(line), ())]   # not a line of ours (POLIGON's)
    if extra:
        print(f"{rel}: both places had the list - the lines of the old maps\\pvp.lst whose maps the new one lacks "
              f"added after its own ({len(extra)})")
        theirs = theirs + (b"" if theirs.endswith(b"\n") or not theirs else eol) + eol.join(extra) + eol
    return theirs


def copy_list(src, dst, rel, counter):
    """A list of PLAYER_LISTS into the game: merged with the player's own lines when the folder has the file (or had
    it at the old place, old_list)."""
    if not os.path.isfile(dst) and old_list(dst, rel) is None:
        copy(src, dst, counter)
        return
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    counter[0] += write(dst, merged_list(patch_text.read(src), dst, rel))


def merged_list(ours, dst, rel):
    """Ours (bytes) merged with the player's file `dst` of PLAYER_LISTS' `rel` (merge_player_list) - with the one at
    its old place (player_list) -, with a line for the log when the player's lines stay."""
    known = PLAYER_LISTS_NC[os.path.normcase(rel)]
    merged = merge_player_list(ours, player_list(dst, rel, known), known["shipped"], known["titles"])
    if merged != ours:
        kept = sum(1 for line in merged.replace(b"\r\n", b"\n").split(b"\n") if list_map(line) is not None) - \
            sum(1 for line in ours.replace(b"\r\n", b"\n").split(b"\n") if list_map(line) is not None)
        print(f"{rel}: the player's own lines kept ({kept} map{'s' if kept != 1 else ''} of their own, "
              f"their titles of ours where they changed them)")
    return merged


def settings_parts(lines):
    """The lines of a settings file (bytes, no line ends) as its sections in their order: [name (lower case, b"" before
    the first header), the index of its header (-1 for b""), the index after its last line that is not empty, its
    keys (lower case; also of a line commented out with ; or #, so a key the player switched off counts as theirs)]."""
    parts = [[b"", -1, 0, set()]]
    for i, line in enumerate(lines):
        text = line.strip()
        if text.startswith(b"[") and b"]" in text:
            parts.append([text[1:text.index(b"]")].strip().lower(), i, i + 1, set()])
            continue
        if text:
            parts[-1][2] = i + 1
        if b"=" in text:
            parts[-1][3].add(text.lstrip(b";#").split(b"=", 1)[0].strip().lower())
    return parts


def merge_player_settings(ours, theirs, shipped=()):
    """The settings file an update writes (PLAYER_SETTINGS) when the player's folder has `theirs` (bytes, None for
    none). A file never changed (equal to ours or to a version we shipped) is replaced by ours. A changed one stays
    as it is - every line, value and comment of theirs, their line ends and bytes - with only what a version of ours
    brings new put in: a key of ours their section does not have (not even commented out) after that section's last
    line, a section of ours they do not have at the end. Nothing of theirs is taken away or changed."""
    if theirs is None or theirs == ours or hashlib.sha256(theirs).hexdigest() in shipped:
        return ours
    eol = b"\r\n" if b"\r\n" in theirs else b"\n" if b"\n" in theirs else b"\r\n"
    their_lines = theirs.replace(b"\r\n", b"\n").split(b"\n")
    last_eol = their_lines[-1] == b""
    if last_eol:
        their_lines.pop()
    our_lines = ours.replace(b"\r\n", b"\n").split(b"\n")
    their_parts = {}
    for part in settings_parts(their_lines):
        known = their_parts.setdefault(part[0], part)   # a section twice: its first place, the keys of both
        known[3] |= part[3]
    inserts, new_sections = [], []   # (the index to put lines at, the lines), the lines of whole sections
    for name, header, end, _ in settings_parts(our_lines):
        mine = their_parts.get(name)
        if mine is None:
            new_sections.append(our_lines[max(header, 0):end])
            continue
        missing = [line for line in our_lines[header + 1:end]
                   if b"=" in line and not line.strip().startswith((b";", b"#")) and
                   line.split(b"=", 1)[0].strip().lower() not in mine[3]]
        if missing:
            inserts.append((mine[2], missing))
    if not inserts and not new_sections:
        return theirs
    out = list(their_lines)
    for at, lines in sorted(inserts, key=lambda x: -x[0]):
        out[at:at] = lines
    for lines in new_sections:
        if out and out[-1].strip():
            out.append(b"")
        out.extend(lines)
    return eol.join(out) + (eol if last_eol else b"")


def merged_settings(ours, dst, rel):
    """Ours (bytes) merged with the player's file `dst` of PLAYER_SETTINGS' `rel` (merge_player_settings), with a
    line for the log when the player's file stays."""
    theirs = patch_text.read(dst)
    merged = merge_player_settings(ours, theirs, PLAYER_SETTINGS_NC[os.path.normcase(rel)]["shipped"])
    if merged != ours:
        print(f"{rel}: the player's own settings kept" + (" (new keys of ours added)" if merged != theirs else ""))
    return merged


def copy_settings(src, dst, rel, counter):
    """A file of PLAYER_SETTINGS into the game: the player's changed one kept (merge_player_settings)."""
    if not os.path.isfile(dst):
        copy(src, dst, counter)
        return
    counter[0] += write(dst, merged_settings(patch_text.read(src), dst, rel))


def merge_player_lists(staged, target):
    """Setup's update (installer.py commit): the build went into a work folder `staged`, so its lists of PLAYER_LISTS
    and its settings files of PLAYER_SETTINGS are merged there with the install folder's before the files that differ
    are put in - a merged file equal to the install's is then left as it is."""
    for rel in list(PLAYER_LISTS) + list(PLAYER_SETTINGS):
        src, dst = os.path.join(staged, rel), os.path.join(target, rel)
        if os.path.isfile(src) and (os.path.isfile(dst) or (rel in PLAYER_LISTS and old_list(dst, rel))):
            ours = patch_text.read(src)
            merged = merged_list(ours, dst, rel) if rel in PLAYER_LISTS else merged_settings(ours, dst, rel)
            if merged != ours:
                write(src, merged)
    merge_player_pages(staged, target)   # the pages put together (pages.py) with the player's edited ones
    retire_old_maps(target)   # POLIGON and the test builds' ironford go (a changed one kept as <name>_OLD)
    move_players_shipped_names(staged, target)   # a player's own folder where a map of ours now goes: kept beside it


def copy_notices(target, counter):
    """NOTICES into the root of `target`: our licence, the repository's text as it is."""
    for name, source in NOTICES.items():
        copy(os.path.join(REPO, source), os.path.join(target, name), counter)


def copy_guides(target, counter):
    """GUIDES into `target`\\guides: the players' guides, the repository's text as it is."""
    for name, source in GUIDES.items():
        copy(os.path.join(REPO, *source.split("/")), os.path.join(target, GUIDES_DIR, name), counter)


def is_dgvoodoo(path):
    """Whether the DLL at `path` is dgVoodoo2's (its name is in its version resource, in UTF-16)."""
    try:
        with open(path, "rb") as f:
            data = f.read()
            return b"dgVoodoo" in data or "dgVoodoo".encode("utf-16-le") in data
    except OSError:
        return False


def layer_info(name, file, note):
    """The description of a drawing layer's folder (draw\\<name>\\layer.ini, src/LocoFix/draw_layer.cpp): the name
    the launcher shows, the DLL that answers the game's DirectDrawCreateEx and DirectDrawEnumerateExA, a note."""
    return (f"; A drawing layer for OpenLocoland's launcher (docs/GUIDE.md \"Other drawing layers\").\r\n"
            f"; Somebody else's program: it runs with the game's rights, and only LocoFixDraw is supported.\r\n"
            f"[layer]\r\nname = {name}\r\nfile = {file}\r\nnote = {note}\r\n").encode("utf-8")


DGVOODOO_NOTE = "dgVoodoo2 (dege.freeweb.hu), as OpenLocoland installed it up to v0.2.14"


def move_dgvoodoo_aside(target):
    """An update of an install up to v0.2.14: dgVoodoo2's files beside the exe (DGVOODOO_ROOT, when its DDraw.dll is
    dgVoodoo's) are moved into draw\\dgVoodoo\\ with a description, so the player's picture of before stays a choice
    of the launcher (LocoFix maps its old Graphics choice onto it, draw_layer.cpp) and no DDraw.dll is left beside the
    exe - which then loads Windows' own, unused while LocoFix's layer or the folder's answers the game. Nothing moves
    when draw\\dgVoodoo\\ has a DDraw.dll already (the files beside the exe stay as they are, the clean-up leaves them).
    Not for a game installed as it is (no LocoFix reads draw\\). Returns the files moved, relative."""
    ddraw = os.path.join(target, "DDraw.dll")
    if not os.path.isfile(ddraw) or not is_dgvoodoo(ddraw):
        return []
    folder = os.path.join(target, DGVOODOO_FOLDER)
    if os.path.isfile(os.path.join(folder, "DDraw.dll")):
        print(f"dgVoodoo2 beside the exe left as it is: {DGVOODOO_FOLDER}{os.sep} has a DDraw.dll already")
        return []
    os.makedirs(folder, exist_ok=True)
    moved = []
    for f in DGVOODOO_ROOT:
        src = os.path.join(target, f)
        if os.path.isfile(src) and not os.path.islink(src):
            os.replace(src, os.path.join(folder, f))
            moved.append(os.path.join(DGVOODOO_FOLDER, f))
    info = os.path.join(folder, DRAW_INFO)
    if not os.path.exists(info):
        with open(info, "wb") as out:
            out.write(layer_info("dgVoodoo", "DDraw.dll", DGVOODOO_NOTE))
    print(f"dgVoodoo2 moved from beside the exe into {DGVOODOO_FOLDER}{os.sep} (a choice of the launcher's "
          f"Graphics list from now on): {', '.join(os.path.basename(m) for m in moved)}")
    return moved


def dev_dgvoodoo(target, counter):
    """--dev: the repository's dgVoodoo2 (external/dgVoodoo2) into draw\\dgVoodoo\\ with its description - the
    comparisons of the test rig (GraphicsApi 0 / the launcher's dgVoodoo line). Never in Setup (release.py carries no
    external\\)."""
    for name, source in DGVOODOO_DEV.items():
        copy(os.path.join(REPO, "external", "dgVoodoo2", source), os.path.join(target, DGVOODOO_FOLDER, name), counter)
    counter[0] += write(os.path.join(target, DGVOODOO_FOLDER, DRAW_INFO),
                        layer_info("dgVoodoo", "DDraw.dll", "dgVoodoo2 of the repository (external/dgVoodoo2), a --dev build"))


def build_as_is(steam, target, done, previous=(), clean=True):
    """The game of a Steam.exe of another version, as it is (AS_IS): the game's own files of the
    folder's root (GAME_ROOT_FILES and GAME_ROOT_DIRS, video\\ too - its intros play), Steam.exe as
    Locoland.exe unchanged, AS_IS_GAME of game/, NOTICES and logs\\; then clean_up. Returns the
    files written, relative (sorted)."""
    print(AS_IS_NOTE)
    foreign = foreign_root_entries(steam)
    if foreign:
        print(f"Steam folder: not the game's, not used: {', '.join(foreign)}")
    copied = [0]
    WRITTEN.clear()
    steam_files = sum(len(files) for _, _, files in os.walk(steam)) or 1
    seen = 0
    for directory, subdirs, files in os.walk(steam):
        rel = safe_relpath(directory, steam)
        if rel == ".":
            subdirs[:] = [d for d in subdirs if d.lower() in GAME_ROOT_DIRS]
        for f in files:
            seen += 1
            done(0.9 * seen / steam_files)
            path = os.path.normpath(os.path.join(rel, f))
            if rel == "." and (f.lower() in AS_IS_SKIPPED or f.lower() not in GAME_ROOT_FILES):
                continue
            dst = os.path.join(target, path)
            if player_data(path) and os.path.exists(dst):
                continue
            copy(os.path.join(directory, f), dst, copied)
    copy(os.path.join(steam, "Steam.exe"), os.path.join(target, OUTPUT_EXE), copied)
    game = os.path.join(REPO, "game")
    for f in AS_IS_GAME:
        copy(os.path.join(game, f), os.path.join(target, f), copied)
    copy_notices(target, copied)
    os.makedirs(os.path.join(target, LOGS), exist_ok=True)
    removed = []
    if clean:
        ours = OWN_ROOT_FILES + os.listdir(game)
        removed = clean_up(target, steam, previous, False, foreign, ours)
    else:
        print("clean-up skipped (--no-clean): nothing of earlier versions removed")
    done(1.0)
    print(f"Done: {target} ({copied[0]} files copied, {len(removed)} of earlier versions removed)")
    return sorted(written_files(target))


INSTALLED_LIST = os.path.join(LOGS, "installed.tsv")
COMPARED_KINDS = (".lgc", ".map", ".vid")


def write_installed(target):
    """logs\\installed.tsv: every file this build put in that a network match compares - objects.res, the scripts
    (*.lgc, the language packs' copies too), the maps and the pictures (*.map, *.vid) - with its size and the first
    16 hex digits of its SHA-256 (src/LocoFix/mp_files.cpp: a file's state - as installed, changed since, not one of
    the install's - for the words of a refused match, and the problem report's list of the files changed since).
    The player's files and the mods are never in it. Returns the number of files listed."""
    root = os.path.normcase(os.path.abspath(target))
    rows = []
    for path in sorted(WRITTEN):
        if not path.startswith(root + os.sep):
            continue
        rel = os.path.relpath(path, root).lower()
        if rel.split(os.sep)[0] in (LOGS, "mods") or not (rel == "objects.res" or rel.endswith(COMPARED_KINDS)):
            continue
        with open(path, "rb") as f:
            data = f.read()
        rows.append(f"{rel}\t{len(data)}\t{hashlib.sha256(data).hexdigest()[:16]}")
    text = ("# OpenLocoland: the files of this install a network match compares - path, size, SHA-256's first 16 hex "
            "digits (tools/build.py write_installed)\r\n" + "".join(r + "\r\n" for r in rows))
    write(os.path.join(target, INSTALLED_LIST), text.encode("utf-8"))
    return len(rows)


UNIT_NAMES = os.path.join("lang", "unit-names.tsv")
UNIT_NAME_LANGUAGES = ("en", "pl", "de", "cs", "hu", "ru")


def unit_names_text(target):
    """lang\\unit-names.tsv of the install `target` (UTF-8 with a BOM, so a spreadsheet reads its letters): a row per
    object of the game's own `[Units]` (the names its packs give, in VID order) - its VID, its internal name in
    objects.res, and its name in each of UNIT_NAME_LANGUAGES as that pack's strings.ini has it (empty where the install
    has no such pack or the pack no such name; a name that refers to another, "{Units:511}", is the one it refers
    to). For a mod's or a map's author, who names a thing by its VID. The mods' own types are not in it, nor a name
    of the packs for a VID objects.res has no object of."""
    import re
    names = {}
    for code in UNIT_NAME_LANGUAGES:
        path = os.path.join(target, "lang", code, "strings.ini")
        if not os.path.isfile(path):
            continue
        cp = f"cp{languages.pack_value(code, 'codepage', '1252')}"
        sections, section = {}, ""
        for line in open(path, "rb").read().decode(cp, errors="replace").splitlines():
            s = line.strip()
            if not s or s[0] == ";":
                continue
            if s[0] == "[":
                section = s[1:].split("]")[0].strip().lower()
            elif "=" in s:
                key, value = s.split("=", 1)
                sections.setdefault(section, {}).setdefault(key.strip().lower(), value.strip())

        def resolved(value, depth=0):   # "{Units:511}": the name of another key, as the game shows it
            return re.sub(r"\{(\w+):([^{}]+)\}", lambda m: resolved(sections.get(m.group(1).lower(), {}).get(
                m.group(2).strip().lower(), m.group(0)), depth + 1) if depth < 8 else m.group(0), value)
        for key, value in sections.get("units", {}).items():
            if key.isdigit():
                names.setdefault(int(key), {})[code] = resolved(value).replace("\t", " ")
    internal = {}
    res = os.path.join(target, "objects.res")
    if os.path.isfile(res):
        for row in res_tool.read_tables(open(res, "rb").read())["objects"]:
            internal[int(row["nvid"])] = row["name"]
    rows = ["\t".join(("VID", "objects.res") + UNIT_NAME_LANGUAGES)]
    for vid in sorted(names):
        if internal and vid not in internal:   # a name of the packs for a type the game does not have (65, 163)
            continue
        rows.append("\t".join([str(vid), internal.get(vid, "")] + [names[vid].get(c, "") for c in UNIT_NAME_LANGUAGES]))
    return "﻿" + "".join(r + "\r\n" for r in rows)


def write_unit_names(target):
    """Writes unit_names_text into the install (at every install and update); the number of files written."""
    return write(os.path.join(target, UNIT_NAMES), unit_names_text(target).encode("utf-8"))


EDITION = None   # what identify_copy found of the copy the last build read (edition_id.identify)


def identify_copy(steam, target, as_is=False):
    """The edition of the copy (edition_id): said in the log as "Game: ...", with the files no
    edition has; logs\\edition.txt of the target, and logs\\edition-report.tsv for an unknown copy."""
    global EDITION
    EDITION = edition_id.identify(steam)
    if as_is:
        EDITION["line"] += ", installed as it is (another exe: none of our changes)"
    print(f"Game: {EDITION['line']}")
    if not EDITION["code"]:
        for p in EDITION["unrecognised"][:20]:
            print(f"  not recognised: {p}")
        if len(EDITION["unrecognised"]) > 20:
            print(f"  ... and {len(EDITION['unrecognised']) - 20} more (logs\\{edition_id.REPORT_FILE})")
    edition_id.record(EDITION, os.path.join(target, LOGS))
    return EDITION


def build(steam, target, locofix=None, captured=None, progress=None, version=None, skip_verify=False, dev=False,
          previous=(), clean=True, language=None, large_address=None):
    """Assembles the game from `steam` into `target`. `locofix` is a prebuilt LocoFix.dll
    (None compiles src/LocoFix), `captured` the folder of language captures (None: captured/
    of the repository), `progress(fraction)` is told how far it is, `dev` copies DEV_FILES.
    `version` is a VERSIONS entry (or None to auto-detect); `skip_verify` bypasses exe checks.
    Then clean_up removes what earlier versions left (`previous`: the files the last install
    recorded), unless `clean` is False. Returns the files written, relative (sorted: the record
    of this install). `language` is the game's language: mods\\textures\\_README.txt is written in its pack
    (in English without it, or when the pack has no note). `large_address` True / False sets or clears the exe's
    large-address-aware flag, None takes patch_exe.LARGE_ADDRESS. Stops with SystemExit and the reason when
    something is wrong."""
    def done(fraction):
        if progress:
            progress(fraction)

    a = argparse.Namespace(steam=steam, target=target)
    global PAGES, PAGES_ROOT, INSTALLED_AT
    PAGES, PAGES_ROOT = None, None
    INSTALLED_AT = (os.path.normcase(os.path.abspath(target)), installed_at(target))   # before this build's record
    if captured:
        languages.CAPTURED = captured
    if not os.path.isfile(os.path.join(a.steam, "Steam.exe")) and not os.path.isfile(os.path.join(a.steam, "Locoland.exe")):
        sys.exit(f"No game in {a.steam}")
    if os.path.normcase(os.path.abspath(a.target)) == os.path.normcase(os.path.abspath(a.steam)):
        sys.exit("The target is the Steam game folder itself - the game is built next to it")
    has_steam = os.path.isfile(os.path.join(a.steam, "Steam.exe"))
    has_locoland = os.path.isfile(os.path.join(a.steam, "Locoland.exe"))
    if has_steam and not steam_exe_original(a.steam, version, skip_verify):
        if skip_verify:
            print(f"Warning: Steam.exe in {a.steam} does not match a known version (continuing with --skip-verify)")
        else:
            sys.exit(MODIFIED_STEAM.format(path=a.steam))
    if has_locoland and has_steam:
        sys.exit(MODIFIED_STEAM.format(path=a.steam) + " (both Steam.exe and Locoland.exe present)")
    identify_copy(a.steam, a.target, as_is=foreign_exe(a.steam, version))
    if foreign_exe(a.steam, version):   # skip_verify (stopped above otherwise): nothing of ours fits
        return build_as_is(a.steam, a.target, done, previous, clean)
    modified = modified_steam_files(a.steam)
    if modified and not skip_verify:
        sys.exit(MODIFIED_FILES.format(path=a.steam, files=describe_modified(modified)))
    # with skip_verify the changes that cannot be placed are left out: their files stay the player's
    unplaced = unplaced_changes(modified)
    for name, problems in modified.items():
        print(f"Warning: {name} is left as in the Steam folder (skip verification: our changes cannot be "
              f"placed in it) - missing: {FEATURE_TEXTS[feature_of(name)]}")
        for change, why in problems:
            print(f"  {safe_relpath(change, REPO)}: {why}")
    foreign = foreign_root_entries(a.steam)
    if foreign:
        print(f"Steam folder: not the game's, not used: {', '.join(foreign)}")
    copied = [0]
    PAGES, PAGES_ROOT = {}, os.path.normcase(os.path.abspath(a.target))   # the pages of a family: one file (write_pages)
    WRITTEN.clear()
    if clean:   # POLIGON and the test builds' ironford go before anything is written: the packs' SANDBOX texts share
        retire_old_maps(a.target)   # their path with POLIGON's (a changed one kept as <name>_OLD, set aside)
    game = os.path.join(REPO, "game")
    from_repo = {os.path.normcase(patch_text.target_name(rel) or rel) for rel in game_files(game)}
    maps = map_overrides(game, a.steam)
    from_repo |= {os.path.normcase(rel) for rel in maps}     # written with the changes

    # the languages first: the English capture makes the root of the game English
    for code, n in languages.capture_all(a.steam).items():
        print(f"captured/{code}: {n} language files captured")
    english = english_files()   # the root's language files: the English ones
    if not english:
        print("captured/en: no English capture - the game's root keeps the language Steam has "
              f"(Steam console: download_depot {languages.STEAM_APP_ID} 352131)")
    steam_files = sum(len(files) for _, _, files in os.walk(a.steam)) or 1
    seen = 0
    for directory, subdirs, files in os.walk(a.steam):
        rel = safe_relpath(directory, a.steam)
        if rel == ".":
            subdirs[:] = [d for d in subdirs if d.lower() in GAME_ROOT_DIRS - SKIPPED_DIRS]
        for f in files:
            seen += 1
            done(0.6 * seen / steam_files)
            path = os.path.normpath(os.path.join(rel, f))
            if rel == "." and (f.lower() in SKIPPED or f.lower() not in GAME_ROOT_FILES):
                continue
            # the repository's files and the patched ones come later (a patch reads the Steam original)
            if os.path.normcase(path) in from_repo:
                continue
            if os.path.normcase(path) in (FORT_CANNON, MENU_BACKGROUND):
                continue
            dst = os.path.join(a.target, path)
            if player_data(path) and os.path.exists(dst):
                continue
            src = os.path.join(directory, f)
            if english and languages.is_language_file(path):
                src = english.get(os.path.normcase(path), src)
            if os.path.normcase(path) in edition_fixes():   # an edition's own script: as every edition has it
                copied[0] += write(dst, steam_original(a.steam, src))
                continue
            copy(src, dst, copied)

    for rel in game_files(game):
        name = patch_text.target_name(rel)
        if name is None:
            if rel.lower() in DEV_FILES and not dev:
                continue
            if os.path.normcase(rel) in PLAYER_LISTS_NC:   # with the player's own lines (merge_player_list)
                copy_list(os.path.join(game, rel), os.path.join(a.target, rel), rel, copied)
                continue
            if os.path.normcase(rel) in PLAYER_SETTINGS_NC:   # the player's changed one kept (merge_player_settings)
                copy_settings(os.path.join(game, rel), os.path.join(a.target, rel), rel, copied)
                continue
            copy(os.path.join(game, rel), os.path.join(a.target, rel), copied)
        elif os.path.normcase(os.path.join(game, rel)) in unplaced:
            copy(os.path.join(a.steam, name), os.path.join(a.target, name), copied)   # warned above
        else:
            try:
                copied[0] += write(
                    os.path.join(a.target, name),
                    patch_text.changed_file(os.path.join(game, rel), os.path.join(a.steam, name),
                                        steam_original(a.steam, os.path.join(a.steam, name))))
            except Exception as e:
                print(f"Patch failed for {rel} -> {name}: {e} (the Steam original instead)")
                copy(os.path.join(a.steam, name), os.path.join(a.target, name), copied)

    done(0.62)
    depots = {code: depot for depot, code in languages.DEPOT_LANGUAGES.items()}
    for code in languages.packs():
        base = languages.build_base(code)
        if not base:
            print(f"lang/{code}: skipped - not downloaded yet (Steam console: "
                  f"download_depot {languages.STEAM_APP_ID} {depots.get(languages.pack_base(code), '?')})")
            continue
        if base == code and languages.fan_pack(code):
            print(f"lang/{code}: built on captured/{code} (an edition of the game in that language): "
                  f"its texts and fonts, ours over them")
        elif base != languages.pack_base(code):
            print(f"lang/{code}: built on captured/{base} (no captured/{languages.pack_base(code)}): "
                  f"its fonts and logo are those of {base}")
        written = languages.install(code, a.steam, a.target, lambda src, dst: copy(src, dst, copied),
                                    lambda path: steam_original(a.steam, path), write, skip=unplaced)
        copied[0] += written
    # the language of the game's root, which the launcher falls back on when the saved pack is gone
    root = "en" if english else root_language(a.steam)
    if root:
        copied[0] += write(os.path.join(a.target, ROOT_LANGUAGE), (root + "\r\n").encode())
    # the thanks pages after the menu's Credits, from lang/thanks.txt: English in the root, each built
    # pack's own where the file has its words (tools/thanks.py)
    built = [code for code in languages.packs() if os.path.isdir(os.path.join(a.target, "lang", code))]
    for path, data in thanks.pages_files(built).items():
        copied[0] += write(os.path.join(a.target, path), data)

    done(0.75)
    # no drawing layer but LocoFix's own: dgVoodoo2 of an older build beside the exe goes into draw\ (a --dev build
    # then puts the repository's there for the test rig's comparisons)
    move_dgvoodoo_aside(a.target)
    if dev:
        dev_dgvoodoo(a.target, copied)
    copy_notices(a.target, copied)
    copy_guides(a.target, copied)

    copy(locofix or build_locofix.build(), os.path.join(a.target, "LocoFix.dll"), copied)
    steam_exe = os.path.join(a.steam, "Steam.exe")
    locoland_exe = os.path.join(a.steam, "Locoland.exe")
    target_exe = os.path.join(a.target, OUTPUT_EXE)
    if os.path.isfile(steam_exe):   # the Steam one: another went to build_as_is
        generate(copied, lambda path: patch_exe.build(steam_exe, path, large_address), target_exe)
    elif os.path.isfile(locoland_exe):
        copy(locoland_exe, target_exe, copied)   # an already patched copy of the game
    else:
        sys.exit(f"No game executable found in {a.steam}")
    done(0.8)
    # only now, when the target folder has all game and repo files: the patch checks
    # which sounds are really missing in the assembled game; then the values of objects.override
    override = os.path.join(game, OBJECTS_OVERRIDE)

    def make_objects_res(path):
        missing = patch_data.fix_objects_res(os.path.join(a.steam, "objects.res"), os.path.join(a.target, "wav"), path)
        changed = res_tool.apply(path, override, path) if os.path.isdir(override) else None
        return missing, changed, patch_data.add_interface_rows(path)
    try:
        missing, changed, interface = generate(copied, make_objects_res, os.path.join(a.target, "objects.res"))
    except res_tool.DataError as e:
        sys.exit(f"objects.res: {e}")
    if missing:
        print(f"objects.res: {len(missing)} sounds without a file -> wav\\null.wav")
    if changed is not None:
        print(f"objects.res: {changed} values changed by game/{OBJECTS_OVERRIDE}")
    vid = os.path.join(a.target, "vid")
    if not generate(copied, lambda path: patch_data.fix_fort_cannon(os.path.join(a.steam, FORT_CANNON), path),
                    os.path.join(a.target, FORT_CANNON)):
        print(f"{FORT_CANNON}: unknown layout, copied without the fix")
    menu_column = generate(copied, lambda back, wide: patch_data.make_menu_background(os.path.join(a.steam, "vid"), back,
                                                                                      wide),
                           os.path.join(a.target, MENU_BACKGROUND), os.path.join(vid, "465wide.bmp"))
    if not menu_column:
        copy(os.path.join(a.steam, MENU_BACKGROUND), os.path.join(a.target, MENU_BACKGROUND), copied)
        print(f"{MENU_BACKGROUND}: unknown picture, copied without OpenLocoland's column and the wide wall")
    if not generate(copied, lambda path: patch_data.make_status_bar_sides(os.path.join(a.steam, "vid", "450sbar.vid"),
                                                                          path), os.path.join(vid, "450side.vid")):
        print("vid\\450sbar.vid: unknown layout, no side tiles for the state bar")
    frames = generate(copied, lambda x2, x3: patch_data.make_minimap_frames(os.path.join(a.steam, "vid", "464map.vid"),
                                                                             x2, x3),
                      os.path.join(vid, "464x2.vid"), os.path.join(vid, "464x3.vid"))
    if not generate(copied, lambda path: patch_data.make_bar_preview(vid, path), os.path.join(vid, "barpreview.bmp")):
        print("vid: unknown state bar pictures, no preview of the interface's size on the settings page")
    if not generate(copied, lambda p1, p2, p3: patch_data.make_minimap_previews(
            os.path.join(a.steam, "vid", "464map.vid"), p1, p2, p3),
            *(os.path.join(vid, "464preview%d.bmp" % k) for k in (1, 2, 3))):
        print("vid\\464map.vid: unknown layout, no minimap preview on the settings page")
    if frames != "enlarged":   # copied: VIDs 950/951 have the original frame, which LocoFix keeps at its size
        print("vid\\464map.vid: " + ("unknown layout, copied as it is" if frames else "missing") +
              " - the minimap keeps its size on high screens")
    if not generate(copied, lambda path: patch_data.make_editor_icons(os.path.join(a.steam, "vid"), path),
                    os.path.join(vid, "939edit.vid")):
        print("vid: unknown images, no icons for the editor bar")
    if not generate(copied, lambda tsv, image: patch_data.make_editor_palette(
            a.steam, os.path.join(game, EDITOR_DATA, "palette.tsv"), tsv, image),
            os.path.join(a.target, "editor", "palette.tsv"), os.path.join(vid, "944pal.vid")):
        print("vid: unknown images, no palette for the editor")
    # the ground painting's textures: where to sample them in the player's campaign grounds
    copy(os.path.join(game, EDITOR_DATA, "textures.tsv"), os.path.join(a.target, "editor", "textures.tsv"), copied)
    # and the folder of the player's own (mods\textures, editor_ground.cpp), made for them to find with its
    # note in the game's language: nothing else of a build ever goes in, so neither the clean-up nor an
    # update touches what they put there
    os.makedirs(os.path.join(a.target, OWN_TEXTURES), exist_ok=True)
    readme, pack = languages.textures_readme(language or "en")
    if readme:
        copied[0] += write(os.path.join(a.target, OWN_TEXTURES, OWN_README), readme)
        if language and pack != language:
            print(f"{os.path.join(OWN_TEXTURES, OWN_README)}: lang/{language} has no note of its own, the English one written")
    if not generate(copied, lambda help_vid, menu_vid: patch_data.make_editor_buttons(
            os.path.join(a.steam, "vid"), help_vid, menu_vid),
            os.path.join(vid, "942help.vid"), os.path.join(vid, "943menu.vid")):
        print("vid: unknown images, no Help and Menu buttons for the editor bar")
    if not generate(copied, lambda path: patch_data.make_custom_edit_icon(os.path.join(a.steam, "vid"), path),
                    os.path.join(vid, "945edit.vid")):
        print("vid: unknown images, no edit icon for the custom maps page")
    if not generate(copied, lambda path: patch_data.make_campaign_way(os.path.join(a.steam, "vid"), path),
                    os.path.join(vid, "971way.vid")):
        print("vid: unknown images, no way for the campaigns' map page")
    # the side column's buttons only on the side column (without them the menu works as before: menu.lgc ol_buttons)
    if not menu_column:
        print("vid: no OpenLocoland buttons for the main menu (no side column for them)")
    elif not generate(copied, lambda path: patch_data.make_menu_buttons(os.path.join(a.steam, "vid"), path),
                      os.path.join(vid, "949olbutt.vid")):
        print("vid: unknown images, no OpenLocoland buttons for the main menu")
    if not generate(copied, lambda plate, lens: patch_data.make_editor_search(os.path.join(a.steam, "vid"), plate, lens),
                    os.path.join(vid, "946search.vid"), os.path.join(vid, "947lens.vid")):
        print("vid: unknown images, no search field for the editor's palette")
    if not generate(copied, lambda page, field: patch_data.make_menu_page(os.path.join(a.steam, "vid"), page) and
                    patch_data.make_menu_field(os.path.join(a.steam, "vid"), field),
                    os.path.join(vid, "964page.vid"), os.path.join(vid, "965field.vid")):
        print("vid: unknown images, no picture and text fields of their own for the MULTIPLAYER page")
    if not generate(copied, lambda path: patch_data.make_options_slot(os.path.join(a.steam, "vid"), path),
                    os.path.join(vid, "973slot.vid")):
        print("vid: unknown images, no bar slot for the settings page's sound row")
    if not generate(copied, lambda path: patch_data.make_editor_sockets(os.path.join(a.steam, "vid"), path),
                    os.path.join(vid, "948sockets.vid")):
        print("vid: unknown images, no sockets for the editor's windows")
    if not generate(copied, lambda path: patch_data.make_editor_bridges(os.path.join(a.steam, "vid"), path),
                    os.path.join(vid, "958bridges.vid")):
        print("vid: unknown images, no pictures for the editor's Bridges tool")
    # the bigger interface's pictures (rows added above), a font also for every language pack that has its own;
    # after the editor's own pictures above (939, 942-944), which the editor's interface size enlarges too
    pictures = []
    for original, enlarged, k in interface:
        pictures.append((original, enlarged, k))
        if original.lower().startswith("fonts\\"):
            for code in sorted(os.listdir(os.path.join(a.target, "lang"))) if os.path.isdir(os.path.join(a.target, "lang")) else []:
                if os.path.isfile(os.path.join(a.target, "lang", code, original)):
                    pictures.append((os.path.join("lang", code, original), os.path.join("lang", code, enlarged), k))
    not_enlarged = generate(copied, lambda *paths: patch_data.make_interface_pictures(a.target, pictures, paths),
                            *(os.path.join(a.target, enlarged) for _, enlarged, _ in pictures))
    if not_enlarged:
        print("interface: not enlarged, copied as they are (LocoFix keeps such a scale at the original size): " +
              ", ".join(sorted(set(not_enlarged))))
    if not generate(copied, lambda path: patch_data.make_logo_board(LOGO_PNG, path), os.path.join(vid, "481logo.vid")):
        sys.exit(f"{LOGO_PNG} is missing - the title board of the intro (vid\\481logo.vid, VID 481) cannot be made")

    done(0.9)
    for rel, folder in maps.items():
        try:
            changed = generate(copied, lambda path: map_tool.apply_map(
                os.path.join(a.steam, rel), folder, path, os.path.join(a.target, "objects.res")),
                os.path.join(a.target, rel))
        except res_tool.DataError as e:
            sys.exit(f"{rel}: {e}")
        print(f"{rel}: {changed} values changed by game/{MAPS_OVERRIDE}/{os.path.basename(folder)}")

    try:
        built = new_maps(game, a.target, copied)
    except res_tool.DataError as e:
        sys.exit(f"game/{MAPS_NEW}: {e}")
    for name in built:
        print(f"maps\\{name}: new map from game/{MAPS_NEW}/{os.path.basename(name)}")
    if dev:   # the tests' map (rigtest, POLIGON's files): into custom_maps\ as a player's map, its paths maps\<name>\...
        for name in sorted(os.listdir(TEST_MAPS)) if os.path.isdir(TEST_MAPS) else []:
            if name.lower() == "lang":   # the packs' texts of the test maps, kept, not installed
                continue
            new_map(os.path.join(TEST_MAPS, name), name, os.path.join(a.target, CUSTOM_MAPS, name), a.target, copied)
            print(f"maps\\custom_maps\\{name}: test map from tools/test_maps/{name} (--dev)")

    copied[0] += write_unit_names(a.target)
    copied[0] += write_pages(a.target)
    copied[0] += write(os.path.join(a.target, FOLDERS_NOTE), languages.folders_readme(language or "en"))

    # the maps' folders and files as this version spells them (an older spelling on disk differs only in case)
    match_case(a.target)
    # the clean-up only now, when everything this build writes is written
    os.makedirs(os.path.join(a.target, LOGS), exist_ok=True)
    write_installed(a.target)
    removed = []
    if clean:
        ours = OWN_ROOT_FILES + os.listdir(game)
        removed = clean_up(a.target, a.steam, previous, dev, foreign, ours)
    else:
        print("clean-up skipped (--no-clean): nothing of earlier versions removed")

    done(1.0)
    print(f"Done: {a.target} ({copied[0]} files copied, {len(removed)} of earlier versions removed)")
    return sorted(written_files(a.target))


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--steam", default=STEAM)
    p.add_argument("--target", default=TARGET)
    p.add_argument("--locofix", help="a prebuilt LocoFix.dll instead of compiling src/LocoFix")
    p.add_argument("--captured", help="the folder of the language captures (default: captured/)")
    p.add_argument("--dev", action="store_true", help="copy the developer helpers run_map.cmd and edit_map.cmd too")
    p.add_argument("--no-clean", action="store_true", help="remove nothing earlier versions left in the target")
    p.add_argument("--skip-verify", action="store_true",
                   help="go on with another Steam.exe and leave the Steam files our changes cannot be placed in as they are")
    p.add_argument("--language", help="the game's language: the note of mods\\textures is written in it (default: English)")
    p.add_argument("--large-address", choices=("on", "off"),
                   help="the exe large-address-aware (4 GB of address space) or not (default: patch_exe.LARGE_ADDRESS)")
    a = p.parse_args()
    build(a.steam, a.target, a.locofix, a.captured, dev=a.dev, clean=not a.no_clean, skip_verify=a.skip_verify,
          language=a.language, large_address=None if a.large_address is None else a.large_address == "on")


if __name__ == "__main__":
    main()
