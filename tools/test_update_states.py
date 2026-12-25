r"""Setup's update over installs as players left them, made at random (changes.md 665, 666, 667), without the game.

    python tools\test_update_states.py [--seeds N] [--first S] [--seed S] [--keep FOLDER] [--interrupt EVERY]

Each seed builds a game folder as a released version installed it (v0.2.14, v0.2.15-beta.1 ... beta.4, the
candidate before the maps' tidy-up, or an earlier build of this layout) - the maps, the lists, the numbered pages of
the menu, the credits and the editor's help in maps\ and in the language packs, Setup's record - and then disturbs it
the ways people do: the game's maps deleted, edited, renamed or copied by hand; maps of their own in maps\, in
custom_maps\ or both, with or without pvp_only.txt, with spaces, capitals, letters with marks, the name of a map of
ours; pvp.lst missing, empty, with their own lines, our old lines, a line twice, a map that is not there, LF, a byte
order mark; pages missing, edited, of numbers we never shipped, empty, read-only, in another code page; leftovers
(custom.lst, custom.lst.bak, a zip, the editor's scratch folders, a half-moved map, a merged file of an update cut
short); packs of some languages only, a pack we never shipped; a campaign; hidden and read-only files. Then it runs
the update as Setup does (installer.finish_interrupted, build.merge_player_lists with installer.commit, build.clean_up,
the record) on the files the new version ships, made here in their shape (the bytes are stand-ins, the names and
places are the release's), and checks:

  1. nothing the player made is gone: every file not equal to a file a version shipped is found afterwards (in place,
     in custom_maps, as a page of a merged file or set aside under logs\), and a file not at its place is named in the
     update's log;
  2. no numbered page file (pages.py) is left in maps\, maps\editor_help\ or a pack's lang\<code>\maps\;
  3. no folder of a map of ours (or POLIGON's, or ironford's) directly in maps\, each map of ours once in custom_maps\
     spelled as we spell it (SANDBOX, PERMAFROST, CLIFFWOOD, the files in them too), no POLIGON nor ironford folder
     in custom_maps\ nor in a pack's lang\<code>\maps\ (a changed one is the player's <name>_OLD);
  4. our maps, the merged files and pvp.lst are ours (but the player's pages and lines);
  5. each of the player's own lines of pvp.lst is there once;
  6. a second update changes nothing; an update stopped after any file operation and run again ends the same;
  7. every map name the game found before (a folder in maps\ or maps\custom_maps\ with a .map) is found after;
  8. a page of one of our packs the player edited is that page of the pack's merged file (the game shows the pack's
     page, so the edit must be there, not only kept);
  9. a map of the player's whose ground was POLIGON's picture has that picture as its own <map>.vid and points at it,
     the rest of its bytes as they were;
 10. POLIGON is told by its content, never by its folder's spelling: no folder sandbox (any case) is left holding
     POLIGON's script, and the new SANDBOX the player changed is kept (as SANDBOX_OLD), never taken for POLIGON.
Besides the seeds, fixed cases of the ground's copy (ground_cases): the map's bytes, a <map>.vid already there, a
read-only map (the update stops before it changes anything).

A seed that fails is printed with what failed; --seed S --keep FOLDER leaves its folders to look at. Cases found by
seeds once are kept below (REGRESSIONS) and run every time.
"""
import argparse
import contextlib
import hashlib
import io
import json
import os
import random
import shutil
import stat
import sys
import tempfile
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import build  # noqa: E402
import installer  # noqa: E402
import pages  # noqa: E402

VERSIONS = ["v0.2.14", "v0.2.15-beta.1", "v0.2.15-beta.2", "v0.2.15-beta.3", "v0.2.15-beta.4", "candidate",
            "tidy-earlier", "tidy-caps"]   # tidy-caps: an install of this very layout (the update over it again)
NEW = "tidy"
SHIPPED = list(build.SHIPPED_CUSTOM)          # SANDBOX, PERMAFROST, CLIFFWOOD
KEYS = [n.lower() for n in SHIPPED]
payload_ironford_texts = []   # the pack texts of ironford a version put in (filled per seed)
RETIRED = ["sandbox", "ironford"]             # POLIGON (up to beta.4; moved to custom_maps by the game), the test builds' SANDBOX
PVP = {"permafrost", "cliffwood"}
CUSTOM = build.CUSTOM_MAPS
LIST = os.path.join(CUSTOM, "pvp.lst")
OLD_LIST = os.path.join("maps", "pvp.lst")
OURS_LIST = open(os.path.join(REPO, "game", LIST), "rb").read()
HEAD = (b"; The maps a network match (HOST GAME on the MULTIPLAYER page) can be played on (LocoFix lan.cpp, "
        b"docs/dev/lockstep-design.md):\r\n"
        b"; \"<map> = <title>\" a line. Both players need the same map; the menu offers only maps that are there; "
        b"the first is chosen at the start.\r\n")
OLD_LIST_BYTES = HEAD + (b"maps\\permafrost\\permafrost.map = PERMAFROST\r\nmaps\\cliffwood\\cliffwood.map = CLIFFWOOD\r\n"
                         b"maps\\sandbox\\sandbox.map = SANDBOX\r\n")
# the list of the test builds of this layout, before the maps' folders were in capitals
EARLIER_LIST = OURS_LIST.replace(b"maps\\PERMAFROST\\PERMAFROST.map", b"maps\\permafrost\\permafrost.map") \
                        .replace(b"maps\\CLIFFWOOD\\CLIFFWOOD.map", b"maps\\cliffwood\\cliffwood.map")
PACKS_NEW = ["cs", "de", "pl", "ru"]
MENU_PAGES = ["menu1.txt", "menu2.txt", "menu3.txt", "menu41.txt", "menu42.txt", "menu43.txt", "menu44.txt",
              "menu51.txt", "menu521.txt", "menu522.txt", "menu523.txt", "menu524.txt", "menu525.txt", "menu526.txt",
              "menu53.txt", "menu54.txt", "menu6.txt", "menu7.txt", "menu8.txt"]
MENU_LISTS = [f"menu{n}.lst" for n in range(1, 9)]
THANKS = ["thanks.lst"] + [f"thanks{n}.txt" for n in range(1, 5)]
HELP = ["edithelp.lst"] + [f"edithelp{n}.txt" for n in range(1, 13)]
LOG_DIR = build.LOGS
RESERVED = {"custom_maps", "custom_story", "script", "outro", "template"} | {f"l{n:02}" for n in range(1, 21)}


def crc(text):
    return zlib.crc32(text.encode("utf-8"))


def at_least(version, other):
    return VERSIONS.index(version) >= VERSIONS.index(other) if version in VERSIONS else True


def page_bytes(place, name, version):
    """A page as `version` shipped it: most pages never change, every third one changed twice."""
    if crc(name) % 3 == 0:
        rev = "r3" if version == NEW else "r2" if at_least(version, "candidate") else "r1"
    else:
        rev = "r0"
    text = f"{place} {name} {rev}\r\nThe page's second line.\r\n"
    return text.encode("cp1250")


def map_files(name, version):
    """A map of ours as `version` shipped it (the map changed with the tidy-up's version)."""
    rev = "2" if version in (NEW, "tidy-earlier", "tidy-caps") else "1"
    files = {f"{name}.map": f"MAP {name} {rev}".encode(),
             f"{name}.lgc": f'// title: {name.upper()}\r\n#define CUSTOM_MAP "maps\\\\{name}\\\\{name}.map"\r\n'.encode(),
             "brief.txt": f"The briefing of {name}.\r\n".encode()}
    if name.lower() in ("sandbox", "ironford"):   # the try-out map's generator named in its script (build.TRYOUT_MARK)
        files[f"{name}.lgc"] += b"// made by tools/tryout_map.py\r\n" if name == "ironford" else b""
    if name == "sandbox":   # POLIGON: its script's mark (build.POLIGON_MARK), its ground picture a player's map may use
        files[f"{name}.lgc"] += b"//#define SANDBOX_DRIVE_TEST 1\r\n"
        files["sandbox.vid"] = b"VID of POLIGON's ground"
    if name.lower() in PVP:
        files["pvp_only.txt"] = b""
    return files


def payload(version, packs):
    """{rel: bytes} of what `version` installed (the files this test is about), and the shipped map folders."""
    out = {}
    old_layout = not version.startswith("tidy")
    shipped = ["sandbox"]
    if at_least(version, "v0.2.15-beta.2"):
        shipped += ["permafrost", "cliffwood"]
    if at_least(version, "candidate"):
        shipped += ["ironford"]
    if version == "tidy-earlier":   # POLIGON retired, the maps in custom_maps\, not in capitals yet
        shipped = ["ironford", "permafrost", "cliffwood"]
    if version in (NEW, "tidy-caps"):
        shipped = SHIPPED
    for name in shipped:
        place = os.path.join("maps", name) if old_layout else os.path.join(CUSTOM, name)
        for f, data in map_files(name, version).items():
            out[os.path.join(place, f)] = data
        if name.lower() in ("sandbox", "ironford"):   # its texts in the packs
            for c in packs:
                out[os.path.join("lang", c, "maps", name, "brief.txt")] = f"{c}: {name} {version == NEW}\r\n".encode()
    for n in (1, 2, 3):
        out[os.path.join("maps", f"l{n:02}", f"l{n:02}.map")] = f"MISSION {n}".encode()
    out[os.path.join("maps", "template", "template.lgc")] = b"// the template\r\n"
    out[os.path.join("maps", "script", "pvp.lgc")] = b"// a script\r\n"
    out[os.path.join("maps", "menu.lgc")] = b"// the menu\r\n"
    out["Locoland.exe"] = f"EXE {version}".encode()
    if at_least(version, "v0.2.15-beta.2"):
        out[OLD_LIST if old_layout else LIST] = OLD_LIST_BYTES if old_layout else \
            OURS_LIST if version in (NEW, "tidy-caps") else EARLIER_LIST
    record = []
    for place, families in [("maps", ("menu", "lists", "thanks", "help"))] + \
                           [(os.path.join("lang", c, "maps"), ("menu", "thanks", "help")) for c in packs]:
        found = {}
        for family in families:
            names = {"menu": MENU_PAGES, "lists": MENU_LISTS, "thanks": THANKS, "help": HELP}[family]
            for name in names:
                data = page_bytes(place, name, version)
                if old_layout:
                    sub = ("editor_help" if at_least(version, "candidate") else "") if family == "help" else ""
                    out[os.path.join(place, sub, name) if sub else os.path.join(place, name)] = data
                else:
                    merged = {"menu": "menu.txt", "lists": "menu.lst", "thanks": "thanks.txt", "help": "editor_help.txt"}[family]
                    found.setdefault(os.path.join(place, merged), {})[name] = data
        for merged, have in found.items():
            out[merged] = pages.merge(have, os.path.basename(merged))
            record += [f"{merged}\t{n}\t{hashlib.sha256(d).hexdigest()}"
                       for n, d in sorted(have.items(), key=lambda kv: pages.page_key(kv[0]))]
    if record:
        out[build.PAGES_RECORD] = ("\n".join(record) + "\n").encode("utf-8")
    return out


def write_file(path, data, when=None):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.exists(path):
        os.chmod(path, stat.S_IWRITE | stat.S_IREAD)
    with open(path, "wb") as f:
        f.write(data)
    if when is not None:
        os.utime(path, (when, when))


class State:
    """A generated install: the folder, what the player made (blobs), their own pvp.lst lines."""

    def __init__(self, target):
        self.target = target
        self.blobs = []        # (where it was, its bytes)
        self.own_lines = {}    # map key -> title (bytes)
        self.what = []         # what was done, for a failure's report
        self.ground = None     # (a map of theirs whose ground is POLIGON's picture, the picture's bytes)
        self.renamed = None    # their title of CLIFFWOOD on an older spelling of its line
        self.ground_image = self.ground_bytes = None


def make_state(seed, target):
    """The install of seed `seed` in `target` (made new). Returns the State."""
    rnd = random.Random(seed)
    st = State(target)
    version = rnd.choice(VERSIONS)
    packs = sorted(rnd.sample(PACKS_NEW, rnd.randint(0, len(PACKS_NEW))))
    st.what.append(f"{version}, packs {packs}")
    files = payload(version, packs)
    payload_ironford_texts[:] = [r for r in files if r.lower().startswith("lang") and "\\ironford\\" in r.lower()]
    installed = time.time() - 100000
    for rel, data in files.items():
        write_file(os.path.join(target, rel), data, installed - 50)
    write_file(os.path.join(target, installer.MANIFEST),
               json.dumps({"version": version, "files": sorted(files)}).encode(), installed)
    later = installed + 5000
    old_layout = not version.startswith("tidy")
    maps = os.path.join(target, "maps")

    def mine(rel, data, why):
        write_file(os.path.join(target, rel), data, later)
        st.blobs.append((rel, data))
        st.what.append(f"{why}: {rel}")

    if version == "tidy-earlier" and rnd.random() < 0.5:
        # POLIGON of an older install, which the game of a test build moved into custom_maps\ (its files' times kept,
        # not in this install's record)
        for f, data in map_files("sandbox", "v0.2.15-beta.4").items():
            write_file(os.path.join(target, CUSTOM, "sandbox", f), data, installed - 900)
        st.what.append("POLIGON moved to custom_maps\\sandbox by the game")
    shipped_here = sorted({os.path.relpath(os.path.dirname(os.path.join(target, rel)), target)
                           for rel in [os.path.relpath(os.path.join(d, f), target) for d, _, fs in os.walk(maps) for f in fs]
                           if rel.lower().endswith(".map") and rel.split(os.sep)[-2].lower() in KEYS + RETIRED})
    # the game's maps: deleted, edited, renamed, copied
    for folder in shipped_here:
        name = os.path.basename(folder)
        roll = rnd.random()
        if roll < 0.15:
            shutil.rmtree(os.path.join(target, folder))
            st.what.append(f"deleted {folder}")
        elif roll < 0.3:
            mine(os.path.join(folder, f"{name}.map"), f"MAP {name} edited {seed}".encode(), "edited a map of ours")
        elif roll < 0.4:
            mine(os.path.join(folder, "notes.txt"), b"my notes", "a file of theirs in a map of ours")
        elif roll < 0.48:
            to = os.path.join("maps", f"my{name}")
            os.rename(os.path.join(target, folder), os.path.join(target, to))
            st.what.append(f"renamed {folder} to {to}")
        elif roll < 0.55:
            to = os.path.join("maps", f"{name} copy")
            shutil.copytree(os.path.join(target, folder), os.path.join(target, to))
            st.what.append(f"copied {folder} to {to}")
        elif roll < 0.62:
            write_file(os.path.join(target, folder, "hiscores"), f"scores {seed}".encode(), later)
            st.what.append(f"high scores in {folder}")
        elif roll < 0.72 and name.lower() == "sandbox":   # POLIGON or the new SANDBOX spelled otherwise by hand
            spelled = rnd.choice([n for n in ("sandbox", "Sandbox", "SANDBOX") if n != name])
            parent = os.path.dirname(os.path.join(target, folder))
            os.rename(os.path.join(parent, name), os.path.join(parent, name + ".x"))
            os.rename(os.path.join(parent, name + ".x"), os.path.join(parent, spelled))
            st.what.append(f"{folder} spelled {spelled}")
    # maps of their own
    names = ["duel", "My Map", "BigOne", "Mapa Łódź", "ChokePoint", "ironford", "permafrost", "Ironford", "sandbox",
             "SANDBOX", "permafrost_2", "Cliffwood_OLD"]
    for i in range(rnd.randint(0, 5)):
        name = rnd.choice(names)
        where = rnd.choice(["root", "custom", "both"] if os.path.isdir(os.path.join(target, CUSTOM)) or rnd.random() < 0.3
                           else ["root"])
        same_bytes = rnd.random() < 0.5
        pvp = rnd.random() < 0.3
        for place in (["maps"] if where == "root" else [CUSTOM] if where == "custom" else ["maps", CUSTOM]):
            folder = os.path.join(place, name)
            data = f"MAP of theirs {name} {seed} {i}".encode() + (b"" if same_bytes else place.encode())
            if os.path.lexists(os.path.join(target, folder, f"{name}.map")):
                continue
            mine(os.path.join(folder, f"{name}.map"), data, "a map of theirs")
            if pvp:
                write_file(os.path.join(target, folder, "pvp_only.txt"), b"", later)
    # a map of theirs whose ground is POLIGON's picture (a copy of POLIGON saved under another name)
    poligon = [os.path.join(target, place, f, "sandbox.vid") for place in ("maps", CUSTOM)
               for f in (os.listdir(os.path.join(target, place)) if os.path.isdir(os.path.join(target, place)) else [])
               if f.lower() == "sandbox"]
    poligon = [v for v in poligon if os.path.isfile(v) and build.poligon_folder(os.path.dirname(v), "x")]
    if poligon and rnd.random() < 0.4:
        image = rnd.choice([b"maps\\sandbox\\sandbox.vid", b"Maps\\SandBox\\SANDBOX.VID",
                            b"C:\\Games\\OpenLocoland\\maps\\sandbox\\sandbox.vid"])
        record = (1024).to_bytes(4, "little") + b"ground\0" + bytes(0x26c) + image + b"\0"
        data = build.write_res(b"MAP ", [(b"OBJ ", [b"\x05\0\0\0car\0", record]), (b"MISC", [b"x"])])
        place = rnd.choice(["maps", CUSTOM]) if os.path.isdir(os.path.join(target, CUSTOM)) else "maps"
        rel = os.path.join(place, "OnPoligon", "OnPoligon.map")
        write_file(os.path.join(target, rel), data, later)
        st.ground = (rel, open(poligon[0], "rb").read())
        st.ground_image, st.ground_bytes = image, data
        st.what.append(f"a map of theirs on POLIGON's ground ({image!r}): {rel}")
    # a text of POLIGON's in a pack, changed
    for c in packs:
        rel = os.path.join("lang", c, "maps", "sandbox", "brief.txt")
        if os.path.isfile(os.path.join(target, rel)) and rnd.random() < 0.3:
            mine(rel, f"my POLIGON text {seed}\r\n".encode(), "a pack's text of POLIGON changed")
    # pvp.lst
    list_rel = OLD_LIST if old_layout else LIST
    roll = rnd.random()
    path = os.path.join(target, list_rel)
    if roll < 0.15 and os.path.exists(path):
        os.remove(path)
        st.what.append("pvp.lst deleted")
    elif roll < 0.25:
        write_file(path, b"", later)
        st.what.append("pvp.lst empty")
    elif roll < 0.8:
        base = open(path, "rb").read() if os.path.isfile(path) else b""
        own = []
        if rnd.random() < 0.3:   # our map's line in an older spelling, their title: ours with their title, once
            base = base.replace(b"maps\\cliffwood\\cliffwood.map = CLIFFWOOD", b"maps\\cliffwood\\cliffwood.map = THE CLIFFS")
            if b"THE CLIFFS" in base:
                st.renamed = b"THE CLIFFS"
                st.what.append("pvp.lst: their title of CLIFFWOOD on beta.4's line")
        for key, title in rnd.sample([(b"maps\\ChokePoint\\ChokePoint.map", b"ChokePoint"), (b"maps\\duel\\duel.map", b"DUEL"),
                                      (b"maps\\gone\\gone.map", b"NOT THERE"), (b"maps\\My Map\\My Map.map", b"MINE")],
                                     rnd.randint(1, 3)):
            own.append(key + b" = " + title)
            st.own_lines[build.list_map(key + b" = " + title)] = title
        if rnd.random() < 0.3:
            own.append(own[0])   # a line twice
        eol = b"\n" if rnd.random() < 0.3 else b"\r\n"
        data = base.replace(b"\r\n", eol) + eol.join(own) + (eol if rnd.random() < 0.7 else b"")
        if rnd.random() < 0.15:
            data = b"\xef\xbb\xbf" + data
        write_file(path, data, later)
        st.what.append(f"pvp.lst with their lines {own}")
    # the pages
    page_files = [rel for rel in files if pages.family_of(rel)]
    merged_files = [rel for rel in files if os.path.basename(rel) in {m for m, _ in pages.FAMILIES}]
    for rel in rnd.sample(page_files, min(len(page_files), rnd.randint(0, 4))):
        roll = rnd.random()
        full = os.path.join(target, rel)
        if roll < 0.3:
            os.remove(full)
            st.what.append(f"deleted {rel}")
        elif roll < 0.7:
            data = open(full, "rb").read() + f"my line {seed}\r\n".encode("cp1250")
            if rnd.random() < 0.3:
                data = "Zażółć gęślą jaźń\r\n".encode("utf-8") + data   # another code page
            mine(rel, data, "edited a page")
            if rnd.random() < 0.3:
                os.chmod(full, stat.S_IREAD)
        elif roll < 0.8:
            mine(rel, b"", "emptied a page")
        else:
            mine(rel, b"x\r\n[menu5.lst]\r\ny\r\n", "a page with a line like a name")
    for rel in rnd.sample(merged_files, min(len(merged_files), rnd.randint(0, 2))):
        have = pages.split(open(os.path.join(target, rel), "rb").read())
        name = rnd.choice(sorted(have))
        have[name] = have[name] + f"edited in the merged file {seed}\r\n".encode()
        write_file(os.path.join(target, rel), pages.merge(have, os.path.basename(rel)), later)
        st.blobs.append((f"{rel}#{name}", have[name]))
        st.what.append(f"edited {name} in {rel}")
    if rnd.random() < 0.2:
        place = rnd.choice(["maps"] + [os.path.join("lang", c, "maps") for c in packs])
        mine(os.path.join(place, "menu999.txt"), f"a page we never shipped {seed}".encode(), "a new page")
    # leftovers
    if rnd.random() < 0.3:
        write_file(os.path.join(maps, "custom.lst"), b"ironford\r\nPOLIGON\r\n", later)
        st.what.append("custom.lst")
    if rnd.random() < 0.3:
        mine(os.path.join("maps", "custom.lst.bak"), f"map1\r\nPOINT {seed}\r\n".encode(), "custom.lst.bak")
    if rnd.random() < 0.2:
        mine(os.path.join("maps", "shared.zip"), f"PK zip {seed}".encode(), "a zip")
    if rnd.random() < 0.2:
        write_file(os.path.join(maps, "_new3", "_new3.map"), b"scratch", later)
        write_file(os.path.join(maps, "_new3", build.SCRATCH_MARK), b"", later)
        st.what.append("a scratch folder")
    if rnd.random() < 0.15:   # a map moved half way: the folder in both places, a file in each
        mine(os.path.join("maps", "half", "half.map"), f"HALF {seed}".encode(), "half moved")
        mine(os.path.join(CUSTOM, "half", "brief.txt"), f"HALF brief {seed}".encode(), "half moved")
    if rnd.random() < 0.15 and old_layout:   # a merged file of an update cut short, beside the loose pages
        have = {n: page_bytes("maps", n, NEW) for n in MENU_PAGES}
        write_file(os.path.join(maps, "menu.txt"), pages.merge(have, "menu.txt"), later)
        st.what.append("maps\\menu.txt of an update cut short")
    if rnd.random() < 0.1:
        mine(os.path.join("maps", "thanks.txt"), f"my own notes {seed}".encode(), "a file of the merged file's name")
    if rnd.random() < 0.15:
        mine(os.path.join("lang", "xx", "maps", "menu1.txt"), f"my language {seed}".encode(), "a pack of theirs")
    if rnd.random() < 0.2:
        mine(os.path.join("maps", "custom_story", "mine", "campaign.txt"), f"my campaign {seed}".encode(), "a campaign")
    if rnd.random() < 0.2 and os.path.isdir(os.path.join(maps, "template")):
        build.hide(os.path.join(maps, "template"))
    return st


def map_names(target):
    out = set()
    for place in ("maps", CUSTOM):
        folder = os.path.join(target, place)
        for f in os.listdir(folder) if os.path.isdir(folder) else []:
            if (f.lower() in RESERVED or build.SCRATCH_DIR.match(f)) and place == "maps":
                continue   # the game's folders; the editor's scratch folders, which an update removes
            sub = os.path.join(folder, f)
            if os.path.isdir(sub) and any(x.lower().endswith(".map") for x in os.listdir(sub)):
                out.add(f.lower())
    return out


class Stop(Exception):
    pass


@contextlib.contextmanager
def stop_after(count):
    """Every file operation of the update counted; the `count`-th raises Stop (the process killed there)."""
    done = [0]
    patched = []

    def wrap(owner, name):
        real = getattr(owner, name)

        def call(*a, **k):
            done[0] += 1
            if count is not None and done[0] == count:
                raise Stop()
            return real(*a, **k)
        setattr(owner, name, call)
        patched.append((owner, name, real))

    import patch_text
    for owner, name in ((os, "remove"), (os, "rename"), (os, "replace"), (os, "rmdir"), (shutil, "copy2"),
                        (shutil, "rmtree"), (patch_text, "write_if_changed"), (installer, "write_json_safely")):
        wrap(owner, name)
    try:
        yield done
    finally:
        for owner, name, real in reversed(patched):
            setattr(owner, name, real)


def update(target, new_files, stop=None):
    """Setup's update of `target` to the files `new_files` ({rel: bytes}), as installer.install runs it (the parts of
    it this is about). Returns (the log, the number of file operations)."""
    log = io.StringIO()
    with contextlib.redirect_stdout(log), stop_after(stop) as done:
        status = {}
        line, put = installer.finish_interrupted(target, status)
        if line:
            print(line)
        manifest = installer.read_manifest(target)
        staged = installer.new_stage(target)
        for rel, data in new_files.items():
            write_file(os.path.join(staged, rel), data)
        installer.commit(target, staged, NEW, status)
        for name in build.HIDDEN_MAPS:
            build.hide(os.path.join(target, "maps", name))
        build.WRITTEN.clear()
        build.wrote(*(os.path.join(target, rel) for rel in new_files))
        build.INSTALLED_AT = None
        previous = sorted(set((manifest or {}).get("files", [])) | set(put))
        build.clean_up(target, None, previous, False, [], [])
        installer.write_json_safely(os.path.join(target, installer.MANIFEST), {"version": NEW, "files": sorted(new_files)})
    return log.getvalue(), done[0]


def snapshot(target):
    out = {}
    for directory, subdirs, files in os.walk(target):
        rel_dir = os.path.relpath(directory, target)
        if rel_dir.split(os.sep)[0] in (LOG_DIR, installer.WORK):
            continue
        for f in files:
            rel = os.path.normpath(os.path.join(rel_dir, f))
            out[rel] = hashlib.sha256(open(os.path.join(directory, f), "rb").read()).hexdigest()
        if not files and not subdirs:
            out[os.path.normpath(rel_dir) + os.sep] = ""
    return out


def contents(target):
    """Every file's bytes and every page of every merged file in `target` (and under logs\\), by SHA-256."""
    found = set()
    for directory, _, files in os.walk(target):
        for f in files:
            data = open(os.path.join(directory, f), "rb").read()
            found.add(hashlib.sha256(data).hexdigest())
            if f.lower() in {m for m, _ in pages.FAMILIES}:
                for page in pages.split(data).values():
                    found.add(hashlib.sha256(page).hexdigest())
    return found


def check_state(st, before_names, log, new_files):
    """The invariants; a list of what failed."""
    t = st.target
    bad = []
    found = contents(t)
    for rel, data in st.blobs:
        if hashlib.sha256(data).hexdigest() not in found:
            bad.append(f"1: {rel} lost")
            continue
        path = os.path.join(t, rel.split("#")[0])
        at_place = "#" not in rel and os.path.isfile(path) and open(path, "rb").read() == data
        if not at_place:
            parts = rel.split("#")[0].split(os.sep)
            named = any(os.sep.join(parts[:k]).lower() in log.lower() for k in range(2, len(parts) + 1))
            if not named:
                bad.append(f"1: {rel} moved, not in the log")
    for directory, _, files in os.walk(t):
        rel_dir = os.path.relpath(directory, t)
        top = rel_dir.split(os.sep)[0]
        if top in (LOG_DIR, installer.WORK):
            continue
        for f in files:
            if pages.family_of(os.path.normpath(os.path.join(rel_dir, f))):
                bad.append(f"2: {os.path.join(rel_dir, f)} left")
    maps = os.path.join(t, "maps")
    for f in os.listdir(maps):
        if f.lower() in KEYS + ["sandbox"] or (f.lower() == "ironford" and build.tryout_copy(os.path.join(maps, f))):
            bad.append(f"3: maps\\{f} left in maps\\")
    on_disk = os.listdir(os.path.join(t, CUSTOM))
    for f in on_disk:
        if (f.lower() in KEYS and f not in SHIPPED) or (f.lower() == "ironford" and build.tryout_copy(os.path.join(t, CUSTOM, f))):
            bad.append(f"3: custom_maps\\{f} (spelled so, or the test builds' try-out map) left")
    custom = {f.lower(): f for f in on_disk}
    for name in SHIPPED:
        if name.lower() not in custom:
            bad.append(f"3: {name} not in custom_maps")
            continue
        inside = os.listdir(os.path.join(t, CUSTOM, custom[name.lower()]))
        for f, data in map_files(name, NEW).items():
            p = os.path.join(t, CUSTOM, custom[name.lower()], f)
            if not os.path.isfile(p) or open(p, "rb").read() != data:
                bad.append(f"4: custom_maps\\{name}\\{f} not ours")
            elif f not in inside:
                bad.append(f"3: custom_maps\\{name}\\{f} not spelled so ({inside})")
    lang = os.path.join(t, "lang")
    for c in os.listdir(lang) if os.path.isdir(lang) else []:
        for f in os.listdir(os.path.join(lang, c, "maps")) if os.path.isdir(os.path.join(lang, c, "maps")) else []:
            if (f.lower() == "sandbox" and f not in SHIPPED) or (f.lower() == "ironford" and any(
                    os.path.normcase(r).startswith(os.path.normcase(os.path.join("lang", c, "maps", f)) + os.sep)
                    for r in payload_ironford_texts)):
                bad.append(f"3: lang\\{c}\\maps\\{f} left")
    for place in ("maps", CUSTOM):
        for f in os.listdir(os.path.join(t, place)) if os.path.isdir(os.path.join(t, place)) else []:
            folder = os.path.join(t, place, f)
            if f.lower() == "sandbox" and os.path.isdir(folder) and any(
                    x.lower().endswith(".lgc") and build.POLIGON_MARK in open(os.path.join(folder, x), "rb").read()
                    for x in os.listdir(folder) if os.path.isfile(os.path.join(folder, x))):
                bad.append(f"10: {place}\\{f} holds POLIGON's script (taken for the new SANDBOX)")
    if st.ground:
        rel, image = st.ground
        folder = os.path.dirname(os.path.join(t, rel))
        name = os.path.basename(folder)
        own = os.path.join(folder, name + ".vid")
        got = build.map_ground(open(os.path.join(t, rel), "rb").read()) if os.path.isfile(os.path.join(t, rel)) else None
        if not os.path.isfile(own) or open(own, "rb").read() != image or got != f"maps\\{name}\\{name}.vid".encode():
            bad.append(f"9: {rel}: its ground {got!r}, {name}.vid {'there' if os.path.isfile(own) else 'missing'}")
        elif build.with_ground(open(os.path.join(t, rel), "rb").read(), st.ground_image) != st.ground_bytes:
            bad.append(f"9: {rel}: bytes other than the ground's name changed")
    blob_shas = {hashlib.sha256(d).hexdigest() for _, d in st.blobs}
    for rel, data in new_files.items():
        if os.path.basename(rel) in {m for m, _ in pages.FAMILIES}:
            got = pages.split(open(os.path.join(t, rel), "rb").read()) if os.path.isfile(os.path.join(t, rel)) else {}
            for name, page in pages.split(data).items():
                mine = pages.find(got, name)
                if mine != page and hashlib.sha256(mine if mine is not None else b"-").hexdigest() not in blob_shas:
                    bad.append(f"4: {rel} page {name} neither ours nor theirs")
    lst = os.path.join(t, LIST)
    data = open(lst, "rb").read() if os.path.isfile(lst) else b""
    lines = [l.rstrip(b"\r") for l in data.split(b"\n")]
    for line in OURS_LIST.split(b"\r\n"):
        key = build.list_map(line)
        if key is None:
            continue
        hits = [l for l in lines if build.list_map(l) == key]
        want = line.replace(b"= CLIFFWOOD", b"= " + st.renamed) if st.renamed and b"CLIFFWOOD.map" in line else line
        if hits != [want]:
            bad.append(f"4: our line {want!r} not once, as we spell it: {hits}")
    if any(build.list_map(l) in build.RETIRED_LINES for l in lines):
        bad.append("4: POLIGON's line left in pvp.lst")
    for key, title in st.own_lines.items():
        hits = [l for l in lines if build.list_map(l) == key]
        if len(hits) != 1 or build.list_title(hits[0]) != title:
            bad.append(f"5: own line {key!r} = {title!r}: {hits}")
    if os.path.exists(os.path.join(t, OLD_LIST)):
        bad.append("4: maps\\pvp.lst left")
    after = map_names(t)
    for name in before_names:
        if name not in after and name != "ironford":   # our ironford is taken away (a changed one kept as SANDBOX_OLD)
            bad.append(f"7: the map {name} not found any more")
    blobs = dict(st.blobs)
    for what in st.what:   # the page of a pack the game shows: the player's edit of it, not only kept somewhere
        rel = what.split(": ", 1)[1] if what.startswith("edited a page: lang\\") else None
        fam = pages.family_of(rel) if rel else None
        if fam and rel in blobs:
            merged = os.path.join(t, fam[0])
            got = pages.find(pages.split(open(merged, "rb").read()), fam[1]) if os.path.isfile(merged) else None
            if got != blobs[rel]:
                bad.append(f"8: {rel} not the page {fam[1]} of {fam[0]}")
    return bad


def run_seed(seed, work, new_files, interrupt=False, keep=False):
    """One seed: (failures, the operations of its update)."""
    base = os.path.join(work, f"s{seed}")
    shutil.rmtree(base, ignore_errors=True)
    target = os.path.join(base, "game")
    try:
        st = make_state(seed, target)
        before_names = map_names(target)
        pristine = os.path.join(base, "before")
        if interrupt:
            shutil.copytree(target, pristine)
        log, ops = update(target, new_files)
        bad = check_state(st, before_names, log, new_files)
        first = snapshot(target)
        log2, _ = update(target, new_files)
        if snapshot(target) != first:
            a, b = first, snapshot(target)
            diff = sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))
            bad.append(f"6: the second update changed {diff[:5]}")
        if interrupt and ops > 1:
            rnd = random.Random(seed * 7919)
            for k in sorted(rnd.sample(range(1, ops + 1), min(3, ops))):
                again = os.path.join(base, f"stop{k}")
                shutil.copytree(pristine, again)
                try:
                    update(again, new_files, stop=k)
                except Stop:
                    pass
                log3, _ = update(again, new_files)
                got = snapshot(again)
                if got != first:
                    diff = sorted(x for x in set(got) | set(first) if got.get(x) != first.get(x))
                    bad.append(f"6: stopped after operation {k} of {ops} and run again: differs {diff[:5]}")
                st_copy = State(again)
                st_copy.blobs, st_copy.own_lines, st_copy.ground, st_copy.renamed = st.blobs, st.own_lines, st.ground, st.renamed
                st_copy.ground_image, st_copy.ground_bytes = st.ground_image, st.ground_bytes
                bad += [f"{b} (stopped after {k})" for b in check_state(st_copy, before_names, log3 + "\n" + log, new_files)]
                if not keep:
                    remove_tree(again)
        if bad:
            bad = [f"seed {seed} ({'; '.join(st.what)}):"] + ["  " + b for b in bad] + \
                  ["  log: " + l for l in log.splitlines() if l.strip()]
        return bad, ops
    finally:
        if not keep:
            remove_tree(base)


def remove_tree(path):
    def writable(func, p, _):
        os.chmod(p, stat.S_IWRITE | stat.S_IREAD)
        func(p)
    shutil.rmtree(path, onerror=writable)


# seeds that once failed, kept (each a case of the rules' history: changes.md 665-667)
REGRESSIONS = [
    2,     # an edited map of ours already in custom_maps (a file of the record changed after the install): kept as _OLD
    7,     # the editor's scratch folder: not a map of the player's (the update removes it)
    22,    # a pack of a language we do not ship: its pages put together too
    130,   # stopped in the clean-up and run again: the old list's POLIGON line is ours, not an extra line of theirs
    154,   # pvp.lst with a byte order mark: its first line is a map's
    385,   # stopped while removing a scratch folder: the empty folder goes at the next run
]


def ground_cases(work):
    """The ground's copy (build.keep_grounds) in fixed cases; a list of what failed."""
    bad = []
    poligon_vid = b"POLIGON's ground " * 1000
    for case in ("plain", "vid there", "read-only"):
        t = os.path.join(work, f"ground-{case.replace(' ', '-')}")
        shutil.rmtree(t, ignore_errors=True)
        files = payload("v0.2.15-beta.4", [])
        for rel, data in files.items():
            write_file(os.path.join(t, rel), data, time.time() - 100000)
        write_file(os.path.join(t, installer.MANIFEST), json.dumps({"version": "v0.2.15-beta.4", "files": sorted(files)}).encode(),
                   time.time() - 99000)
        write_file(os.path.join(t, "maps", "sandbox", "sandbox.vid"), poligon_vid, time.time() - 100000)
        image = b"maps\\sandbox\\sandbox.vid"
        record = (1024).to_bytes(4, "little") + b"ground\0" + bytes(0x26c) + image + b"\0" + b"TAIL"
        data = build.write_res(b"MAP ", [(b"OBJ ", [b"\x05\0\0\0car\0", record, b"\x07\0\0\0x"]), (b"MISC", [b"abc"])])
        mp = os.path.join(t, CUSTOM, "mine", "mine.map")
        write_file(mp, data)
        if case == "vid there":
            write_file(os.path.join(t, CUSTOM, "mine", "mine.vid"), b"another picture of theirs")
        if case == "read-only":
            os.chmod(mp, stat.S_IREAD)
        log = io.StringIO()
        try:
            with contextlib.redirect_stdout(log):
                build.retire_old_maps(t)
            stopped = None
        except build.GroundNotKept as e:
            stopped = str(e)
        own = "mine_poligon.vid" if case == "vid there" else "mine.vid"
        if case == "read-only":
            if not stopped or not os.path.isfile(os.path.join(t, "maps", "sandbox", "sandbox.map")) or \
                    open(mp, "rb").read() != data or os.path.exists(os.path.join(t, CUSTOM, "mine", "mine.vid.ground")):
                bad.append(f"ground, read-only map: not stopped before any change ({stopped})")
        else:
            new = open(mp, "rb").read()
            want = f"maps\\mine\\{own}".encode()
            # the bytes: the name and the lengths only (the same as splicing it by hand), the tail after the name kept
            k = data.index(image)
            by_hand = bytearray(data[:k] + want + data[k + len(image):])
            delta = len(want) - len(image)
            u32 = lambda b, at: int.from_bytes(b[at:at + 4], "little")
            by_hand[4:8] = (u32(data, 4) + delta).to_bytes(4, "little")
            by_hand[16:20] = (u32(data, 16) + delta).to_bytes(4, "little")
            rec_at = data.index(record) - 4
            by_hand[rec_at:rec_at + 4] = (len(record) + delta).to_bytes(4, "little")
            if stopped or build.map_ground(new) != want or not os.path.isfile(os.path.join(t, CUSTOM, "mine", own)) or \
                    open(os.path.join(t, CUSTOM, "mine", own), "rb").read() != poligon_vid or \
                    (len(want) - len(image)) % 2 == 0 and new != bytes(by_hand) or b"TAIL" not in new:
                bad.append(f"ground, {case}: {build.map_ground(new)!r}, {stopped}")
            if case == "vid there" and open(os.path.join(t, CUSTOM, "mine", "mine.vid"), "rb").read() != b"another picture of theirs":
                bad.append("ground, vid there: their mine.vid changed")
            if os.path.exists(os.path.join(t, "maps", "sandbox")):
                bad.append(f"ground, {case}: POLIGON not taken away after the copy")
        os.chmod(mp, stat.S_IWRITE | stat.S_IREAD)
        remove_tree(t)
    return bad


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--seeds", type=int, default=50)
    p.add_argument("--first", type=int, default=1)
    p.add_argument("--seed", type=int)
    p.add_argument("--keep", help="a folder to leave the seed's folders in")
    p.add_argument("--interrupt", type=int, default=10, help="stop and run again for every N-th seed (0: never)")
    a = p.parse_args()
    sys.stdout.reconfigure(errors="backslashreplace")
    seeds = [a.seed] if a.seed is not None else REGRESSIONS + list(range(a.first, a.first + a.seeds))
    work = a.keep or tempfile.mkdtemp(prefix="update_states_")
    os.makedirs(work, exist_ok=True)
    new_files = payload(NEW, PACKS_NEW)
    failed, ops_total, started = [], 0, time.time()
    grounds = ground_cases(work)
    if grounds:
        failed.append("ground")
        print("\n".join(grounds))
    try:
        for seed in seeds:
            interrupt = a.interrupt and (seed % a.interrupt == 0 or a.seed is not None)
            bad, ops = run_seed(seed, work, new_files, interrupt=interrupt, keep=bool(a.keep))
            ops_total += ops
            if bad:
                failed.append(seed)
                print("\n".join(bad))
    finally:
        if not a.keep:
            shutil.rmtree(work, ignore_errors=True)
    print(f"{len(seeds)} seeds, {len(failed)} failed{(': ' + ', '.join(map(str, failed))) if failed else ''}; "
          f"{ops_total} file operations of updates; {time.time() - started:.1f} s")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
