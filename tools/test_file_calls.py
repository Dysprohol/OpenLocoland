r"""Every way LocoFix.dll hands a file name to Windows, against the players' maps' folder (docs/dev/maps-folders.md).

A map in maps\custom_maps\<name>\ is still named maps\<name>\... by the game, the scripts and LocoFix; maps_place.cpp
places such a path where the map lies, in the import slots hook_own_imports replaces. A call that takes a path and is
not one of them would miss the map's folder. So:

1. LocoFix.dll's import table, read from the built file: every kernel32 import whose name says it may take a path
   (File, Directory, Path, Profile, Library, Module, Process, Notification, ...) is hooked (read from maps_place.cpp's
   own list), or on NEVER below with the reason it never carries maps\<name>\..., or on HANDLE (it takes a handle,
   gives a name back or takes no path at all). A new import fails until it is put in one of them.
2. The kernel32 functions LocoFix fetches by GetProcAddress (past the hooks, on purpose) are on DYNAMIC with the reason.
3. The calls that give a file name to another DLL, which opens the file itself past LocoFix's import table (WIC,
   LoadImage, the shell, the file dialogs, ...): each file's count of each such call is on OUTSIDE with what its path
   is - a dialog's or a fixed folder's real path, or a map's name path placed by hand (maps_place_path). A new call or
   one more of an old kind fails until it is said here.

    python tools/test_file_calls.py [LocoFix.dll]      (default build/LocoFix/LocoFix.dll; tools/build_locofix.py)
"""
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src", "LocoFix")

MAY_TAKE_PATH = re.compile(r"File|Directory|Path|Profile|Library|Module|Process|Notification|Volume|Drive|Disk|Link|"
                           r"Pipe|Search|Mailslot|Backup|Encrypt|Decrypt|Compress")

NEVER = {
    "CreateProcessA": "restart.cpp starts the game's own exe again (its command line)",
    "FindFirstChangeNotificationA": "custom_maps.cpp watches the whole maps\\ folder by its real path, custom_maps\\ "
                                    "inside it (the subtree)",
    "GetFullPathNameA": "no disk access: a name made whole to compare two names of one kind (editor.cpp same_file) or "
                        "to show one (the map picture's box: the placed path)",
    "GetLongPathNameW": "report.cpp: the user's profile folder, to keep it out of a report",
    "GetShortPathNameW": "report.cpp: the user's profile folder, to keep it out of a report",
    "GetPrivateProfileStringA": "strings.ini / Locoland.cfg (language.cpp's pack redirect of the exe's own calls) and "
                                "draw\\<layer>\\layer.ini (draw_gateway.cpp, draw_voodoo.cpp)",
    "GetPrivateProfileIntA": "strings.ini / Locoland.cfg (language.cpp's pack redirect of the exe's own calls)",
    "GetPrivateProfileStringW": "imported only as mods_key.cpp's chain (it notes settings read while the mods' pictures "
                                "are made); no LocoFix code calls it - and an .ini is no map's file",
    "GetPrivateProfileIntW": "imported only as mods_key.cpp's chain; no LocoFix code calls it",
    "GetFullPathNameW": "no disk access: mods_key.cpp makes a path whole for its key",
    "SetCurrentDirectoryA": "the game's folder at the start (locofix.cpp), and back after a file dialog (editor.cpp)",
    "SetDllDirectoryA": "draw_gateway.cpp: the drawing layer's folder draw\\<layer>",
    "LoadLibraryA": "system DLLs and the drawing layers by name",
    "LoadLibraryW": "system DLLs by name",
    "LoadLibraryExA": "system DLLs and the drawing layers by name",
    "LoadLibraryExW": "system DLLs by name",
}

HANDLE = {
    "CompareFileTime", "FindClose", "FindNextChangeNotification", "FindNextFileA", "FindNextFileW", "FlushFileBuffers",
    "FreeLibrary", "FreeLibraryAndExitThread", "GetCurrentDirectoryA", "GetCurrentProcess", "GetCurrentProcessId",
    "GetFileInformationByHandleEx", "GetFileSize", "GetFileSizeEx", "GetFileType", "GetFinalPathNameByHandleA",
    "GetModuleFileNameA", "GetModuleFileNameW", "GetTempPathA",   # GetTempPathA gives the system's folder back
    "GetModuleHandleA", "GetModuleHandleExA", "GetModuleHandleExW",
    "GetModuleHandleW", "GetProcessAffinityMask", "GetProcessHeap", "IsWow64Process", "K32EnumProcessModules",
    "K32GetModuleInformation", "K32GetProcessMemoryInfo", "OpenProcess", "ReadFile", "SetEndOfFile",
    "SetFileInformationByHandle", "SetFilePointer", "SetFilePointerEx", "TerminateProcess", "ExitProcess", "WriteFile",
    # no path at all, the name only looks like it
    "GetSystemTimeAsFileTime", "IsProcessorFeaturePresent", "GetProcessDpiAwareness", "SetProcessDpiAwareness",
    "GetProcessDEPPolicy", "SetProcessDEPPolicy", "GetProcessTimes", "GetFileInformationByHandle", "SetFileTime",
    "GetExitCodeProcess", "QueryFullProcessImageNameW",
    # a FILETIME pointer, no path: the static runtime of newer MSVC (14.52) imports it, 14.29's does not
    "GetSystemTimePreciseAsFileTime",
}

DYNAMIC_WHY = ("maps_move.cpp: the move works on the disk's own paths (maps\\<name> into maps\\custom_maps\\<name> and "
               "logs\\maps-moved.txt), past the placing on purpose")
DYNAMIC = {("maps_move.cpp", n): DYNAMIC_WHY for n in
           ("CreateDirectoryW", "FindFirstFileW", "FindNextFileW", "FindClose", "GetFileAttributesW", "MoveFileExW")}

OUTSIDE_CALLS = re.compile(
    r"\b(InitializeFromFilename|CreateDecoderFromFilename|SHCreateStreamOnFile\w*|LoadImage[AW]?|LoadCursorFromFile[AW]?|"
    r"ShellExecute(?:Ex)?[AW]?|SHFileOperation[AW]?|ILCreateFromPath[AW]?|SHCreateItemFromParsingName|SHParseDisplayName|"
    r"lpstrInitialDir|PlaySound[AW]?|mciSendString[AW]?|URLDownloadToFile[AW]?|RenderFile|AddSourceFilter|"
    r"Gdip\w*FromFile\w*|Gdip\w*ToFile\w*)\b")   # kernel32's own (CreateFile2, CopyFile2 ...): the import table's check

OUTSIDE = {
    ("custom_maps.cpp", "SHFileOperationW"): (1, "the Recycle Bin: the map's folder placed by hand (maps_place_path)"),
    ("draw_voodoo.cpp", "lpstrInitialDir"): (1, "a dialog's start folder: the drawing layer's folder, a real path"),
    ("draw_voodoo.cpp", "ShellExecuteW"): (1, "a web page"),
    ("editor.cpp", "SHCreateItemFromParsingName"): (1, "the map dialog's start folder, placed by hand in choose_map, or "
                                                       "the desktop"),
    ("editor_ground_io.cpp", "CreateDecoderFromFilename"): (1, "IMPORT GROUND's pictures: a dialog's real path, or one "
                                                               "typed - placed by hand in open_picture"),
    ("editor_ground_io.cpp", "InitializeFromFilename"): (1, "EXPORT GROUND's pictures: a dialog's real path, or one typed - "
                                                            "placed by hand in the export's write"),
    ("editor_ground.cpp", "CreateDecoderFromFilename"): (1, "the own ground textures: mods\\textures, or a map's mod's "
                                                            "folder placed by hand in read_own_textures"),
    ("goals_block.cpp", "LoadImageA"): (1, "the game's fonts\\ (or the pack's lang\\<code>\\fonts\\)"),
    ("interface_texts.cpp", "LoadImageA"): (1, "cursores\\ (the game's cursors)"),
    ("interface_texts.cpp", "LoadCursorFromFileA"): (1, "cursores\\ (the game's cursors; the exe's import slot)"),
    ("map_picture.cpp", "InitializeFromFilename"): (1, "the map picture: the map's folder placed by hand, or Screens\\"),
    ("menu_version.cpp", "LoadImageA"): (1, "the game's fonts\\ and vid\\ pictures of the menu"),
    ("mod_icons.h", "CreateDecoderFromFilename"): (1, "a mod's own icon: mods.cpp write_icons places a map's mod's path "
                                                      "by hand"),
    ("mods_window.cpp", "ShellExecuteW"): (1, "the game's mods\\ and maps\\ folders, logs\\mods.txt"),
    ("options.cpp", "ShellExecuteW"): (1, "a web page (the guide)"),
    ("report.cpp", "ILCreateFromPathW"): (1, "the report's zip on the desktop"),
    ("report.cpp", "ShellExecuteW"): (2, "a web page, and the game's folder"),
    ("script_safety.cpp", "ShellExecuteA"): (1, "a web link a map's script asks for, after the player's yes"),
    ("update_check.cpp", "ShellExecuteW"): (2, "the downloaded update and its Setup"),
}


def imports(path):
    """{dll (lower case): [names]} of a PE file's import table."""
    d = open(path, "rb").read()
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    if d[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a PE file")
    sections, opt_size = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", d, opt)[0]
    wide = magic == 0x20B
    dirs = opt + (112 if wide else 96)
    imp_rva = struct.unpack_from("<I", d, dirs + 8)[0]
    table = [struct.unpack_from("<IIII", d, opt + opt_size + 40 * i + 8) for i in range(sections)]

    def off(rva):
        for vsize, va, rsize, raw in table:
            if va <= rva < va + max(vsize, rsize):
                return raw + rva - va
        raise ValueError(f"rva {rva:#x} in no section")

    def cstr(o):
        return d[o:d.index(b"\0", o)].decode("ascii")

    out = {}
    o = off(imp_rva)
    while True:
        names_rva, _, _, name_rva, first = struct.unpack_from("<IIIII", d, o)
        if not name_rva:
            break
        dll = cstr(off(name_rva)).lower()
        t = off(names_rva or first)
        size, fmt, flag = (8, "<Q", 1 << 63) if wide else (4, "<I", 1 << 31)
        while True:
            v = struct.unpack_from(fmt, d, t)[0]
            if not v:
                break
            if not v & flag:
                out.setdefault(dll, []).append(cstr(off(v & 0x7FFFFFFF) + 2))
            t += size
        o += 20
    return out


def hooked():
    text = open(os.path.join(SRC, "maps_place.cpp"), encoding="utf-8").read()
    body = text[text.index("const Hook hooks[] = {"):]
    body = body[:body.index("\n    };")]
    return set(re.findall(r'\{"(\w+)", reinterpret_cast', body))


def code(text):
    """The text without its comments and its string literals' insides (a call named in a comment is not a call)."""
    text = re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r'"(?:\\.|[^"\\\n])*"', '""', text)


def main():
    dll = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "LocoFix", "LocoFix.dll")
    failed = []
    hooks = hooked()
    if len(hooks) < 10:
        failed.append(f"maps_place.cpp's hook_own_imports list not read ({len(hooks)} names)")
    table = imports(dll)
    k32 = table.get("kernel32.dll", [])
    if not k32:
        failed.append(f"{dll}: no kernel32 imports read")
    seen = {"hooked": [], "never": [], "handle": []}
    for name in sorted(k32):
        if not MAY_TAKE_PATH.search(name):
            continue
        if name in hooks:
            seen["hooked"].append(name)
        elif name in NEVER:
            seen["never"].append(name)
        elif name in HANDLE:
            seen["handle"].append(name)
        else:
            failed.append(f"kernel32 {name}: imported, may take a path, and neither hooked (maps_place.cpp "
                          f"hook_own_imports) nor on NEVER / HANDLE here")
    for name in sorted(set(NEVER) | HANDLE):
        if name in hooks:
            failed.append(f"{name}: hooked and on a list of the unhooked")
    # 2. kernel32 functions fetched by name, past the hooks
    for f in sorted(os.listdir(SRC)):
        if not f.endswith((".cpp", ".h")):
            continue
        text = code(open(os.path.join(SRC, f), encoding="utf-8", errors="replace").read())
        raw = open(os.path.join(SRC, f), encoding="utf-8", errors="replace").read()
        raw = re.sub(r"//[^\n]*|/\*.*?\*/", "", raw, flags=re.S)
        for m in re.finditer(r'GetProcAddress\s*\([^,;]+,\s*"(\w+)"', raw):
            n = m.group(1)
            if MAY_TAKE_PATH.search(n) and n not in HANDLE and (f, n) not in DYNAMIC and n not in NEVER:
                failed.append(f"{f}: GetProcAddress \"{n}\" may take a path, past the hooks - not on DYNAMIC")
        # 3. file names given to other DLLs
        counts = {}
        for m in OUTSIDE_CALLS.finditer(text):
            counts[m.group(1)] = counts.get(m.group(1), 0) + 1
        for n, c in sorted(counts.items()):
            want = OUTSIDE.get((f, n))
            if not want:
                failed.append(f"{f}: {n} x{c} hands a file name past LocoFix's import table - not on OUTSIDE")
            elif want[0] != c:
                failed.append(f"{f}: {n} x{c}, OUTSIDE says {want[0]} ({want[1]})")
        for (of, n), (c, _) in OUTSIDE.items():
            if of == f and n not in counts:
                failed.append(f"{f}: {n} on OUTSIDE ({c}) but not called any more - take it off")
    names = {f for f, _ in OUTSIDE} | {f for f, _ in DYNAMIC}
    for f in sorted(names):
        if not os.path.exists(os.path.join(SRC, f)):
            failed.append(f"{f}: on a list, not in src/LocoFix")
    for f in failed:
        print("FAIL", f)
    print(f"kernel32 imports that may take a path: {len(seen['hooked'])} hooked, {len(seen['never'])} never a map's "
          f"({', '.join(seen['never'])}), {len(seen['handle'])} by a handle or giving a name; "
          f"{len(OUTSIDE)} kinds of calls past the table said")
    if failed:
        sys.exit(1)
    print("all passed")


if __name__ == "__main__":
    main()
