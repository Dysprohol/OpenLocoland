r"""Builds the release: build\release\Setup.exe, the installer of OpenLocoland.

    .venv\Scripts\pip install -r tools\requirements-release.txt
    .venv\Scripts\python tools\release.py [--zip]

1. the version: `git describe --tags --always --dirty` (a commit without a tag gives its
   short hash),
2. LocoFix.dll compiled with that version (build\release\LocoFix; build_locofix.py, needs
   Visual Studio) - the player gets it prebuilt,
3. the payload in build\release\payload: our files only, in the repository's layout - game\
   (patches, our files, the new maps, the editor's tables), lang\, LICENSE (build.py puts it into
   the game folder as OpenLocoland-LICENSE.txt), LocoFix.dll - no drawing layer of anyone else (the
   game draws through LocoFix's own; external\dgVoodoo2 is the developers'), version.txt and
   payload.txt (the list of its files, which Setup checks before it builds). Nothing of the game: the installer
   assembles it from the player's Steam copy (build.py); the payload is checked against the
   game's file names and extensions before it is packed, and every new map in it is read as an install
   reads it (check_maps). A file Setup would carry that git neither tracks nor ignores stops the build
   before step 2 (untracked_rule; --allow-untracked builds anyway, the version marked +untracked),

4. PyInstaller freezes tools\installer.py (with build.py and the modules it imports, Pillow
   included) and the payload into one Setup.exe (--onefile --windowed), which needs neither
   Python nor Visual Studio on the player's machine. The exe gets a Windows version resource
   (version_resource: the version's numbers, "OpenLocoland Setup", the company "OpenLocoland" -
   the project, never a person) and its own manifest (MANIFEST: asInvoker, system DPI aware, long
   paths, the common controls), and no UPX (--noupx: a packed exe looks like what packers hide).
   PyInstaller runs with PYTHONHASHSEED=0, so two builds of one commit are the same files apart
   from timestamps (tools/compare_builds.py; the release workflow, .github/workflows/release.yml).
5. with --zip (off by default) also the same Setup as one folder (PyInstaller --onedir: Setup.exe and
   its _internal\ folder, nothing unpacked into %TEMP% when it runs) packed into
   build\release\Setup.zip - Setup.exe at the zip's root, as the launcher's update check
   (update_check.cpp, PREFER_SETUP_ZIP) expects it. Not a release asset unless the maintainer makes
   it one; the one-file Setup.exe stays the asset every installed launcher finds.
6. with --x86 <python> (off by default) also a 32-bit Setup, build\release\Setup-x86.exe: the same
   installer, payload, version resource and manifest frozen by a 32-bit Python 3.13 (a venv of its own
   with the pinned packages, docs/dev/release.md "A 32-bit Setup"), so it runs on a 32-bit Windows too.
   The game is 32-bit already; only Setup was not. Setup.exe is built first and comes out the same.
"""
import argparse
import os
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "tools"))
import build  # noqa: E402
import build_locofix  # noqa: E402
from safe_path import safe_relpath  # noqa: E402

OUT = os.path.join(REPO, "build", "release")
PAYLOAD = os.path.join(OUT, "payload")
PAYLOAD_LIST = "payload.txt"   # installer.PAYLOAD_LIST
PAYLOAD_ZIP = "payload.zip"    # installer.PAYLOAD_ZIP
# extensions of game files that never belong in the payload (our own files of these kinds are
# .tsv/.json/.txt/.lgc tables, patches and texts; pictures are made at install time)
GAME_KINDS = {".exe", ".res", ".vid", ".map", ".bmp", ".wav", ".ogg", ".avi", ".mpg", ".flc", ".tga", ".cur"}


def git(*args):
    return subprocess.run(["git", *args], cwd=REPO, capture_output=True, text=True, check=True).stdout.strip()


def version():
    return git("describe", "--tags", "--always", "--dirty")


# Of tools\ Setup carries only what an install runs: installer.py with the modules of tools\ it imports
# (install_modules) and the folders of data they read beside themselves. The frozen build.py puts
# _MEIPASS\tools first on sys.path, so these modules are loaded from the payload and find tools\icon and
# tools\editions by their own __file__. Everything else of tools\ is the developers' - the test rig's
# PowerShell scripts, the tests, the Ghidra scripts, the release tools - and stays out: an install never ran
# it, and an installer that unpacks scripts which drive windows and start programs is what an antivirus's
# sandbox reports (Kaspersky's named a PowerShell detection for v0.2.14-beta.5's Setup, 2026-12-04).
TOOLS_DATA = ("icon", "editions")

# What the frozen Python would bring along and an install never uses, left out of Setup: OpenSSL (the installer
# opens no connection; hashlib has its own SHA-256 without it), Pillow's AVIF, WebP, colour management and
# FreeType (the installer reads and writes PNG and BMP and draws no text with Pillow), and Tcl's 600 time zone
# files (Tk never asks for them). It makes Setup a quarter smaller (33.5 MB -> 25.2 MB), and an installer that
# says it downloads nothing no longer carries a TLS library. It does not by itself change what the antivirus
# engines say (VirusTotal, 2026-12-04: the same three as before).
UNUSED_MODULES = ("ssl", "_ssl", "_hashlib", "PIL._avif", "PIL._webp", "PIL._imagingcms", "PIL._imagingft")
UNUSED_DATA = ("_tcl_data/tzdata/",)


def install_modules():
    """The names of the modules of tools/ an install runs: installer and every module of tools/ it imports,
    itself or through another (the import statements anywhere in their files)."""
    import ast
    tools = os.path.join(REPO, "tools")
    seen, todo = set(), ["installer"]
    while todo:
        name = todo.pop()
        if name in seen:
            continue
        seen.add(name)
        with open(os.path.join(tools, name + ".py"), "rb") as f:
            tree = ast.parse(f.read())
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                names = [a.name for a in node.names]
            elif isinstance(node, ast.ImportFrom) and node.module and not node.level:
                names = [node.module]
            else:
                continue
            todo += [n.split(".")[0] for n in names if os.path.isfile(os.path.join(tools, n.split(".")[0] + ".py"))]
    return seen


def carried(rel, modules=None):
    """`rel` (a path of the repository, / or \\) is one Setup carries: under game\\ or lang\\, or of tools\\ an
    install module or a file of TOOLS_DATA (collect)."""
    parts = rel.replace("\\", "/").split("/")
    top = parts[0].lower()
    if top in ("game", "lang"):
        return True
    if top != "tools" or len(parts) < 2:
        return False
    if len(parts) == 2:
        return parts[1].lower().endswith(".py") and parts[1][:-3] in (install_modules() if modules is None else modules)
    return parts[1].lower() in TOOLS_DATA


def untracked_files(repo=REPO):
    """The files Setup would carry that git does not know and does not ignore (changes.md 598): a file
    under game\\ that was never added is left out of the payload, and an install that needs it fails on
    the player's computer. Ignored files (local test output, the rule's purpose) are not listed."""
    out = subprocess.run(["git", "ls-files", "--others", "--exclude-standard", "--", "game", "lang", "tools"],
                         cwd=repo, capture_output=True, text=True, check=True).stdout
    modules = install_modules()
    return sorted(p for p in out.splitlines() if p and carried(p, modules))


UNTRACKED_MARK = "+untracked"   # the version of a build made with --allow-untracked (version.txt, the title)


def untracked_rule(untracked, allow):
    """What the build does with the untracked files: stops naming them, or with --allow-untracked goes on
    and returns the mark its version takes ("" when there are none)."""
    if not untracked:
        return ""
    if not allow:
        sys.exit(f"{len(untracked)} file(s) Setup would carry are not in git (neither tracked nor ignored) and "
                 "would be left out of it:\n" + "\n".join(f"  {p}" for p in untracked) +
                 "\nAdd them to git (or remove or ignore them); --allow-untracked builds anyway, as a build "
                 f"marked {UNTRACKED_MARK} that is no release.")
    print(f"--allow-untracked: {len(untracked)} file(s) not in git are left out; the version is marked "
          f"{UNTRACKED_MARK}")
    return UNTRACKED_MARK


def map_folders(game):
    """The folders of game\\maps.new an install packs as maps, as build.new_maps walks them: (relative
    name, folder)."""
    root = os.path.join(game, build.MAPS_NEW)
    found = []
    for name in sorted(os.listdir(root)) if os.path.isdir(root) else []:
        folder = os.path.join(root, name)
        if not os.path.isdir(folder):
            continue
        if name.lower() == build.CAMPAIGNS:
            for campaign in sorted(os.listdir(folder)):
                where = os.path.join(folder, campaign)
                for entry in sorted(os.listdir(where)) if os.path.isdir(where) else []:
                    if os.path.isdir(os.path.join(where, entry)):
                        found.append((f"{name}/{campaign}/{entry}", os.path.join(where, entry)))
        else:
            found.append((name, folder))
    return found


def check_maps(payload=PAYLOAD):
    """Every new map of the payload is read as an install reads it (changes.md 598): a map.json map and a
    ground of its own are packed (map_tool.pack, into a scratch file); a map made from the game's
    (base.json) names its map, and a ground that takes part of the game's picture has the pictures of its
    own that fill_base reads - those two need the player's game, which a build has not. The problems,
    one line each ("game/maps.new/SANDBOX/vid: ...ground.png: No such file ..."); empty when all is read."""
    import json
    import tempfile
    import map_tool
    def said(e, folder):   # a file that is not there by its name in the map's folder, as the base case says it
        for cause in (e, e.__cause__, e.__context__):   # map_tool says an OSError as a DataError of its own
            if isinstance(cause, FileNotFoundError) and cause.filename:
                return f"{safe_relpath(cause.filename, folder).replace(os.sep, '/')}: missing"
        return str(e)
    problems = []
    scratch = tempfile.mkdtemp(prefix="release_check_")
    try:
        for rel, folder in map_folders(os.path.join(payload, "game")):
            where = f"game/{build.MAPS_NEW}/{rel}"
            try:
                if os.path.isfile(os.path.join(folder, build.BASE_MAP)):
                    if not json.load(open(os.path.join(folder, build.BASE_MAP), encoding="utf-8")).get("map"):
                        problems.append(f"{where}/{build.BASE_MAP}: no \"map\"")
                elif os.path.isfile(os.path.join(folder, "map.json")):
                    map_tool.pack(folder, os.path.join(scratch, "map"))
                else:
                    problems.append(f"{where}: no map.json")
            except (map_tool.DataError, OSError, ValueError, KeyError, TypeError) as e:
                problems.append(f"{where}: {said(e, folder)}")
            vid = os.path.join(folder, "vid")
            if not os.path.isfile(os.path.join(vid, "vid.json")):
                continue
            try:
                if map_tool.load_json(os.path.join(vid, "vid.json")).get("base"):
                    for f in ("ground.png", "height.png", map_tool.BASE_MASK, "tiles.tsv"):
                        if not os.path.isfile(os.path.join(vid, f)):
                            problems.append(f"{where}/vid: {f}: missing")
                else:
                    map_tool.pack(vid, os.path.join(scratch, "vid"))
            except (map_tool.DataError, OSError, ValueError, KeyError, TypeError) as e:
                problems.append(f"{where}/vid: {said(e, vid)}")
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    return problems


def check_zip(zip_path, payload=PAYLOAD):
    """The payload's zip holds every file payload.txt lists (installer.missing_own_files checks that list
    after unpacking): the names missing from it."""
    import zipfile
    with open(os.path.join(payload, PAYLOAD_LIST), encoding="utf-8") as f:
        listed = {line.strip().replace(os.sep, "/") for line in f if line.strip()}
    with zipfile.ZipFile(zip_path) as z:
        names = set(z.namelist())
    return sorted(listed - names)


def collect(dll, ver):
    if os.path.isdir(PAYLOAD):
        shutil.rmtree(PAYLOAD)
    for folder in ("game", "lang"):
        shutil.copytree(os.path.join(REPO, folder), os.path.join(PAYLOAD, folder))
    os.makedirs(os.path.join(PAYLOAD, "tools"))
    for module in sorted(install_modules()):
        shutil.copy2(os.path.join(REPO, "tools", module + ".py"), os.path.join(PAYLOAD, "tools", module + ".py"))
    for folder in TOOLS_DATA:
        shutil.copytree(os.path.join(REPO, "tools", folder), os.path.join(PAYLOAD, "tools", folder))
    for f in build.DEV_FILES:   # the developers' helpers of game\, which only a --dev build copies
        os.remove(os.path.join(PAYLOAD, "game", f))
    # no drawing layer of anyone else: the game draws through LocoFix's own (LocoFixDraw), and external\dgVoodoo2
    # stays the developers' (build.py --dev); a player's own layer goes into draw\<name>\ (docs/GUIDE.md)
    # the licence text build.py puts into the game folder (build.NOTICES: LICENSE), at its place in the
    # repository's layout, where the frozen build.py reads it
    for source in list(build.NOTICES.values()) + list(build.GUIDES.values()):   # and the guides (build.GUIDES)
        if not os.path.isfile(os.path.join(PAYLOAD, source)):
            os.makedirs(os.path.dirname(os.path.join(PAYLOAD, source)) or PAYLOAD, exist_ok=True)
            shutil.copy2(os.path.join(REPO, source), os.path.join(PAYLOAD, source))
    shutil.copy2(dll, os.path.join(PAYLOAD, "LocoFix.dll"))
    open(os.path.join(PAYLOAD, "version.txt"), "w", encoding="utf-8").write(ver + "\n")

    # only files git knows (no local test output: ignored files; an untracked one stopped the build before,
    # untracked_rule, unless --allow-untracked) and no game file
    tracked = {os.path.normcase(os.path.normpath(p)) for p in git("ls-files", "game", "lang", "tools").splitlines()}
    for directory, _, files in os.walk(PAYLOAD):
        for f in files:
            rel = safe_relpath(os.path.join(directory, f), PAYLOAD)
            top = rel.split(os.sep)[0].lower()
            if top in ("game", "lang", "tools") and os.path.normcase(rel) not in tracked:
                os.remove(os.path.join(directory, f))
                print(f"left out (not in git): {rel}")
            elif os.path.splitext(f)[1].lower() in GAME_KINDS:
                sys.exit(f"{rel}: looks like a game file - not packed")
    # what an install reads of the payload is there: a map's picture left out above (an ignored file) stops
    # the build here, not the player's install (changes.md 598)
    problems = check_maps()
    if problems:
        sys.exit("the payload misses what an install reads:\n" + "\n".join(f"  {p}" for p in problems))
    # the list of the payload's files, which Setup checks before it builds (installer.missing_own_files):
    # a file an antivirus took from what the bootloader unpacked is then named at once
    files = sorted(safe_relpath(os.path.join(d, f), PAYLOAD) for d, _, fs in os.walk(PAYLOAD) for f in fs)
    with open(os.path.join(PAYLOAD, PAYLOAD_LIST), "w", encoding="utf-8") as f:
        f.write("\n".join(files) + "\n")


def pack_payload():
    """The payload as one zip, build\\release\\payload.zip: what Setup carries (installer.unpack_payload puts it
    back as files at the start). The same bytes from the same files: the names sorted, one fixed date, so the
    release workflow's Setup can be compared with a local one.

    Why one file and not 740 loose ones in PyInstaller's archive: on VirusTotal (2026-12-04) Kaspersky called
    every Setup that carried game\\, lang\\ and tools\\ as loose files HEUR:Trojan.Win32.Generic - v0.2.14-beta.5
    and six test builds - and none of 13 test builds without one of the three, nor the build with the very
    same files in this zip. The name follows the archive's shape, not any file in it."""
    import zipfile
    path = os.path.join(OUT, PAYLOAD_ZIP)
    files = sorted(safe_relpath(os.path.join(d, f), PAYLOAD) for d, _, fs in os.walk(PAYLOAD) for f in fs)
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for rel in files:
            info = zipfile.ZipInfo(rel.replace(os.sep, "/"), date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            with open(os.path.join(PAYLOAD, rel), "rb") as f:
                z.writestr(info, f.read(), compresslevel=9)
    return path


# The manifest of Setup.exe: PyInstaller's own (asInvoker, the Windows versions it is made for, long
# paths, the common controls 6) and DPI awareness for the whole system's scale, which Tk follows (its
# fonts are in points; installer.py scales the few sizes given in pixels): without it Windows
# stretches the window as a picture on a screen with a scale above 100 %, blurred.
MANIFEST = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3">
    <security>
      <requestedPrivileges>
        <requestedExecutionLevel level="asInvoker" uiAccess="false"/>
      </requestedPrivileges>
    </security>
  </trustInfo>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1">
    <application>
      <supportedOS Id="{e2011457-1546-43c5-a5fe-008deee3d3f0}"/>
      <supportedOS Id="{35138b9a-5d96-4fbd-8e2d-a2440225f93a}"/>
      <supportedOS Id="{4a2f28e3-53b9-4441-ba9c-d69d4a4a6e38}"/>
      <supportedOS Id="{1f676c76-80e1-4239-95bb-83d0f6d0da78}"/>
      <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>
    </application>
  </compatibility>
  <application xmlns="urn:schemas-microsoft-com:asm.v3">
    <windowsSettings>
      <dpiAware xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">true</dpiAware>
      <dpiAwareness xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">system</dpiAwareness>
      <longPathAware xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">true</longPathAware>
    </windowsSettings>
  </application>
  <dependency>
    <dependentAssembly>
      <assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls" version="6.0.0.0" processorArchitecture="*" publicKeyToken="6595b64144ccf1df" language="*"/>
    </dependentAssembly>
  </dependency>
</assembly>
"""


version_numbers = build_locofix.version_numbers   # the same numbers as LocoFix.dll's version resource


def version_resource(ver, path):
    """Writes PyInstaller's description of the version resource (--version-file) to `path`."""
    numbers = version_numbers(ver)
    strings = [("CompanyName", "OpenLocoland"),
               ("FileDescription", f"OpenLocoland {ver} Setup"),
               ("FileVersion", ver),
               ("InternalName", "Setup"),
               ("LegalCopyright", build_locofix.COPYRIGHT),   # installer.CREDIT in the window
               ("OriginalFilename", f"OpenLocoland-{ver}-Setup.exe"),
               ("ProductName", "OpenLocoland Setup"),
               ("ProductVersion", ver),
               ("Comments", "Builds OpenLocoland from the player's own Steam copy of Locoland")]
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"""VSVersionInfo(
  ffi=FixedFileInfo(filevers={numbers}, prodvers={numbers}, mask=0x3f, flags=0x0, OS=0x40004,
                    fileType=0x1, subtype=0x0, date=(0, 0)),
  kids=[
    StringFileInfo([StringTable('040904B0', [{", ".join(f"StringStruct({k!r}, {v!r})" for k, v in strings)}])]),
    VarFileInfo([VarStruct('Translation', [1033, 1200])])
  ]
)
""")


def pack_zip(folder, zip_path):
    """The one-folder Setup `folder` (Setup.exe, _internal\\) as a deflated zip, Setup.exe at its root."""
    import zipfile
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for directory, _, files in os.walk(folder):
            for f in sorted(files):
                path = os.path.join(directory, f)
                z.write(path, safe_relpath(path, folder).replace(os.sep, "/"))


def pins():
    """The packages pinned in tools/requirements-release.txt: {name: version}."""
    found = {}
    with open(os.path.join(REPO, "tools", "requirements-release.txt"), encoding="utf-8") as f:
        for line in f:
            line = line.split("#")[0].strip()
            if "==" in line:
                name, ver = line.split("==")
                found[name.strip().lower()] = ver.strip()
    return found


# Pinned packages the 32-bit build does without: they are the developers' tools (tools/requirements.txt), no module
# of Setup imports them (the 64-bit Setup holds nothing of them either), and they have no 32-bit wheel for
# Python 3.13 (capstone 5.0.9: 2026-12-10).
X86_NOT_NEEDED = {"capstone"}


def check_x86(python):
    """`python` (--x86) is a 32-bit Python of the same version as this one, with every pinned package (but
    X86_NOT_NEEDED) at its pinned version: else the release stops, before anything is frozen."""
    probe = ("import importlib.metadata as m, json, struct, sys\n"
             "names = json.loads(sys.argv[1])\n"
             "def v(n):\n"
             "    try: return m.version(n)\n"
             "    except m.PackageNotFoundError: return None\n"
             "print(json.dumps([list(sys.version_info[:3]), struct.calcsize('P') * 8, {n: v(n) for n in names}]))")
    import json
    wanted = pins()
    try:
        out = subprocess.run([python, "-I", "-c", probe, json.dumps(sorted(wanted))], capture_output=True, text=True,
                             check=True).stdout
    except (OSError, subprocess.CalledProcessError) as e:
        sys.exit(f"--x86 {python}: does not run ({e})")
    ver, bits, found = json.loads(out)
    if bits != 32:
        sys.exit(f"--x86 {python}: a {bits}-bit Python, not a 32-bit one")
    if tuple(ver) != tuple(sys.version_info[:3]):
        sys.exit(f"--x86 {python}: Python {'.'.join(map(str, ver))}, not {'.'.join(map(str, sys.version_info[:3]))} "
                 "as the 64-bit build's")
    wrong = [f"{n} {found[n] or 'missing'} (pinned {v})" for n, v in sorted(wanted.items())
             if n not in X86_NOT_NEEDED and (found[n] or "").lower() != v.lower()]
    if wrong:
        sys.exit(f"--x86 {python}: not the pinned packages of tools/requirements-release.txt: {', '.join(wrong)}")


def main():
    p = argparse.ArgumentParser(description="Builds build\\release\\Setup.exe (and with --zip Setup.zip, with --x86 "
                                            "Setup-x86.exe).")
    p.add_argument("--zip", action="store_true",
                   help="also the one-folder Setup packed as build\\release\\Setup.zip (not a release asset by default)")
    p.add_argument("--x86", metavar="PYTHON",
                   help="also a 32-bit Setup, build\\release\\Setup-x86.exe, frozen by this 32-bit Python (python.exe "
                        "of a venv with the pinned packages)")
    p.add_argument("--x86-pins", metavar="FILE",
                   help="only write the pinned packages the 32-bit build needs (tools\\requirements-release.txt but "
                        "X86_NOT_NEEDED) to FILE, for pip install -r in its venv, and stop")
    p.add_argument("--allow-untracked", action="store_true",
                   help="build although files Setup would carry are not in git (they are left out); the version "
                        f"is marked {UNTRACKED_MARK}, a local build that is no release")
    a = p.parse_args()
    if a.x86_pins:
        with open(a.x86_pins, "w", encoding="utf-8") as f:
            f.write("".join(f"{n}=={v}\n" for n, v in pins().items() if n not in X86_NOT_NEEDED))
        return
    if a.x86:
        check_x86(a.x86)
    ver = version() + untracked_rule(untracked_files(), a.allow_untracked)
    print(f"OpenLocoland {ver}")
    dll = build_locofix.build(os.path.join(OUT, "LocoFix"), ver)
    print(f"LocoFix.dll: {dll}")
    collect(dll, ver)
    payload_zip = pack_payload()
    missing = check_zip(payload_zip)
    if missing:
        sys.exit(f"{payload_zip} misses files payload.txt lists:\n" + "\n".join(f"  {m}" for m in missing))
    tools = os.path.join(REPO, "tools")
    work = os.path.join(OUT, "pyinstaller")
    icon = os.path.join(tools, "icon", "openlocoland.ico")   # tools/make_icon.py
    os.makedirs(work, exist_ok=True)
    version_file, manifest = os.path.join(work, "version.txt"), os.path.join(work, "Setup.manifest")
    version_resource(ver, version_file)
    with open(manifest, "w", encoding="utf-8") as f:
        f.write(MANIFEST)
    def freeze(shape, dist, workpath, python=sys.executable):
        # in two steps, the spec file between them: PyInstaller's command line can leave modules out, but
        # not files a hook collects (UNUSED_DATA)
        os.makedirs(workpath, exist_ok=True)
        subprocess.run([python, "-m", "PyInstaller.utils.cliutils.makespec", shape, "--windowed",
                        "--noupx", "--version-file", version_file, "--manifest", manifest,
                        "--name", "Setup", "--specpath", workpath,
                        "--paths", tools, "--add-data", f"{payload_zip}{os.pathsep}.",
                        "--icon", icon, "--add-data", f"{icon}{os.pathsep}.",
                        *[x for module in UNUSED_MODULES for x in ("--exclude-module", module)],
                        os.path.join(tools, "installer.py")], check=True)
        spec = os.path.join(workpath, "Setup.spec")
        with open(spec, encoding="utf-8") as f:
            text = f.read()
        if text.count("\npyz = PYZ(") != 1:
            sys.exit(f"{spec}: not the spec file release.py knows (no single 'pyz = PYZ(' line)")
        text = text.replace("\npyz = PYZ(", "\na.datas = [d for d in a.datas if not d[0].replace('\\\\', '/')"
                            f".startswith({UNUSED_DATA!r})]\npyz = PYZ(")
        with open(spec, "w", encoding="utf-8") as f:
            f.write(text)
        subprocess.run([python, "-m", "PyInstaller", "--noconfirm", "--clean",
                        "--distpath", dist, "--workpath", workpath, spec], check=True,
                       # a fixed hash seed: with a random one PyInstaller writes base_library.zip's entries
                       # in another order each time (the release workflow's Setup is compared with a local one)
                       env={**os.environ, "PYTHONHASHSEED": "0"})
    freeze("--onefile", OUT, work)
    setup = os.path.join(OUT, "Setup.exe")
    print(f"{setup}: {os.path.getsize(setup) / 1e6:.1f} MB, version {ver}")
    if a.zip:
        onedir = os.path.join(OUT, "onedir")
        freeze("--onedir", onedir, os.path.join(OUT, "pyinstaller-onedir"))
        zip_path = os.path.join(OUT, "Setup.zip")
        pack_zip(os.path.join(onedir, "Setup"), zip_path)
        print(f"{zip_path}: {os.path.getsize(zip_path) / 1e6:.1f} MB (one folder; not a release asset by default)")
    if a.x86:
        # frozen into a folder of its own (the same name, Setup, so the spec and the archive are made as the
        # 64-bit one's), then moved beside Setup.exe under its own name
        x86 = os.path.join(OUT, "x86")
        freeze("--onefile", x86, os.path.join(OUT, "pyinstaller-x86"), a.x86)
        setup_x86 = os.path.join(OUT, "Setup-x86.exe")
        os.replace(os.path.join(x86, "Setup.exe"), setup_x86)
        print(f"{setup_x86}: {os.path.getsize(setup_x86) / 1e6:.1f} MB, 32-bit, version {ver}")


if __name__ == "__main__":
    main()
