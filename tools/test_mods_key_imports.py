r"""Test that the mods' key (src\LocoFix\mods_key.cpp, changes.md 593) sees every way LocoFix reads a file or a setting.

    python tools\test_mods_key_imports.py [LocoFix.dll]      (default: build\LocoFix\LocoFix.dll - build_locofix.py first)

The key notes what the making of the mods' atlases and shadows reads by hooking LocoFix.dll's own imports; a read that
goes by another call would be missing from the key, and a start would keep pictures made of something that changed.
So every call the built DLL imports (its import table and its delay-load table) that touches a file, a folder, the
registry, an ini or the environment must be either in mods_key.cpp's hook table or in ALLOWED below with the reason
it cannot change what the making reads. A DLL that is not in KNOWN_DLLS fails too (a new library may read files its
own way). The C runtime is linked in and reads through those imports - except getenv, which reads its own copy of
the environment: the sources the making runs through (MAKING) may not call it.

The hooks are put into the import table only (mods_key.cpp hook_imports): a hook-table call the DLL delay-loads would
go past them, so it fails. So does a call that reaches Windows past the import table from MAKING: a hook-table
function's address taken there (outside mods_key.cpp's own saved originals), GetProcAddress, or a function pointer
read from the game's own import table (IAT_...) called outside the game-side hook it serves (GAME_SIDE).

Prints N, the number of hook-table calls the DLL imports: a test-mode game's LocoFix.log says the same N in
"mods' key: N of LocoFix.dll's file and setting imports noted". Exit code 1 on a failure.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from pe_imports import imports  # noqa: E402

SRC = os.path.join(REPO, "src", "LocoFix")
KNOWN_DLLS = {"kernel32.dll", "user32.dll", "advapi32.dll", "gdi32.dll", "winmm.dll", "ws2_32.dll", "iphlpapi.dll",
              "winhttp.dll", "bcrypt.dll", "shell32.dll", "ole32.dll", "comdlg32.dll"}
# A name that touches a file, folder, the registry, an ini or the environment.
TOUCHES = re.compile(r"File(?!Time)|^Reg(Open|Query|Get|Enum|Load|Save|Notify|Create|Set|Delete|Close|Copy|Connect|"
                     r"Override)|Profile|Find|Directory|Path|Environment|^_l|^Nt|^Zw|^SH|^Shell|Stream|Mapping|MapView|"
                     r"Drag|Library|Module|Resource|Drive|Volume|^#")
# ws2_32 is imported by ordinals: the sockets of the network mode, never a file
ORDINALS_OK = {"ws2_32.dll"}
HANDLE = "works on a handle a hooked call opened (a read of a file noted at its open)"
WRITE = "writes or removes - what the making writes is its outputs, checked by their size and time"
ALLOWED = {
    "ReadFile": HANDLE, "SetFilePointer": HANDLE, "SetFilePointerEx": HANDLE, "GetFileSize": HANDLE,
    "GetFileSizeEx": HANDLE, "GetFileType": HANDLE, "GetFileInformationByHandle": HANDLE,
    "GetFileInformationByHandleEx": HANDLE, "GetFinalPathNameByHandleA": HANDLE, "FindNextFileA": HANDLE,
    "FindNextFileW": HANDLE, "FindClose": HANDLE, "FindNextChangeNotification": HANDLE,
    "WriteFile": WRITE, "FlushFileBuffers": WRITE, "SetEndOfFile": WRITE, "SetFileInformationByHandle": WRITE,
    "SetFileAttributesA": WRITE, "SetFileAttributesW": WRITE, "CreateDirectoryA": WRITE, "CreateDirectoryW": WRITE,
    "RemoveDirectoryA": WRITE, "RemoveDirectoryW": WRITE, "DeleteFileA": WRITE, "DeleteFileW": WRITE,
    "MoveFileA": WRITE, "MoveFileExA": WRITE, "MoveFileExW": WRITE, "SHFileOperationW": WRITE,
    "RegCreateKeyExA": WRITE, "RegSetValueExA": WRITE, "RegDeleteValueA": WRITE,
    "RegOpenKeyExA": "opens a key and reads no value - the values are read by RegQueryValueEx / RegGetValue / "
                     "RegEnumValue, hooked",
    "RegCloseKey": "closes a key",
    "FindFirstChangeNotificationA": "waits for a change, reads nothing",
    "GetFullPathNameA": "makes a path from a name and the current folder - no file is looked at",
    "GetFullPathNameW": "makes a path from a name and the current folder - no file is looked at",
    "SetCurrentDirectoryA": "sets the folder relative names start from; the key keeps every path made whole",
    "GetTempPathA": "the folder for temporary files, where a page of a merged page file is written as a delete-on-close "
                    "copy (maps_place.cpp serve_page) - no file is looked at by it; the making runs on the game's thread "
                    "inside the open of objects.res and opens no page",
    "GetCurrentDirectoryA": "the folder relative names start from; the key keeps every path made whole",
    "SetDllDirectoryA": "where DLLs are looked for: code, not what the making reads",
    "LoadLibraryA": "loads code, not data the making reads", "LoadLibraryW": "loads code, not data the making reads",
    "LoadLibraryExA": "loads code, not data the making reads", "LoadLibraryExW": "loads code, not data the making reads",
    "FreeLibrary": "unloads code", "FreeLibraryAndExitThread": "unloads code",
    "GetModuleHandleA": "a loaded module's handle", "GetModuleHandleW": "a loaded module's handle",
    "GetModuleHandleExA": "a loaded module's handle", "GetModuleHandleExW": "a loaded module's handle",
    "GetModuleFileNameA": "a loaded module's path; LocoFix.dll's own bytes are in the key by their hash",
    "GetModuleFileNameW": "a loaded module's path; LocoFix.dll's own bytes are in the key by their hash",
    "K32GetModuleInformation": "a loaded module's place in memory", "K32EnumProcessModules": "the loaded modules",
    "FindResourceW": "LocoFix.dll's own resources, part of its bytes (in the key by its hash)",
    "LoadResource": "LocoFix.dll's own resources, part of its bytes (in the key by its hash)",
    "LockResource": "LocoFix.dll's own resources, part of its bytes (in the key by its hash)",
    "SizeofResource": "LocoFix.dll's own resources, part of its bytes (in the key by its hash)",
    "SetEnvironmentVariableA": WRITE, "SetEnvironmentVariableW": WRITE,
    "GetEnvironmentStringsW": "the C runtime's copy of the environment at its start (getenv's): see MAKING",
    "FreeEnvironmentStringsW": "frees that copy",
    "LoadCursorFromFileA": "the mouse cursor's file, read by the cursor's code when a window is made, not by the making",
    "DragAcceptFiles": "a window takes dropped files: input", "DragQueryFileW": "a dropped file's name: input",
    "DragFinish": "ends a drop",
    "SHGetKnownFolderPath": "the player's Downloads, Desktop or AppData folder's path, for the update and the "
                            "problem report - never in the making",
    "SHCreateItemFromParsingName": "a dialog's folder for the editor's files: never in the making",
    "SHOpenFolderAndSelectItems": "shows a file in Explorer (the problem report)",
    "ShellExecuteA": "opens a page or a folder for the player", "ShellExecuteW": "opens a page or a folder for the player",
    "#155": "shell32 ILFree: frees an item list (showing a file in Explorer)",
    "#190": "shell32 ILCreateFromPathW: an item list for showing a file in Explorer",
    "GetOpenFileNameW": "the player's file dialog: never in the making",
}
# The sources whose code runs while the pictures are made (mods.cpp make_outputs and what it calls).
MAKING = ["mods.cpp", "mods_key.cpp", "mod_icons.h", "mods_merge.h", "vid_shadow.h", "language.cpp"]
# A pointer read from the game's import table may be called only in these functions (file -> names): the hooks of the
# game's own calls - its opens of its files, its ini reads, its launcher's dialog - never the making's reads (the
# making runs inside CreateFileA_mods, before it calls the pointer; the game's thread waits there meanwhile).
GAME_SIDE = {"mods.cpp": {"CreateFileA_mods", "GetPrivateProfileStringA_mods", "DialogBoxParamA_mods"}}


def code_of(f):
    return [l.split("//")[0] for l in open(os.path.join(SRC, f), encoding="utf-8", errors="replace")]


def bodies(lines, names):
    """The line numbers inside the functions `names` (from the signature to the first line that is a lone '}')."""
    inside, out = False, set()
    for i, line in enumerate(lines):
        if not inside and re.search(r"\b(" + "|".join(map(re.escape, names)) + r")\s*\(", line) and not line.startswith(" "):
            inside = True
        if inside:
            out.add(i)
            if line.rstrip() == "}":
                inside = False
    return out


def past_the_hooks(table):
    """Ways the MAKING sources could reach a hooked call without the import table."""
    failed = []
    for f in MAKING:
        lines = code_of(f)
        for i, line in enumerate(lines, 1):
            # replace_iat(IAT_x, &X, ...): X's address is what the game's table must hold before it is replaced -
            # compared, never called
            if f != "mods_key.cpp" and "replace_iat(" not in line:
                for n in re.findall(r"&\s*(?:::)?(\w+)\b", line):
                    if n in table:
                        failed.append(f"src\\LocoFix\\{f}:{i} takes {n}'s address: a call through it goes past the hook")
            if "GetProcAddress" in line:
                failed.append(f"src\\LocoFix\\{f}:{i} calls GetProcAddress: a call found so goes past the hooks")
        pointers = set()
        for line in lines:
            m = re.search(r"\b(\w+)\s*=\s*\*\s*reinterpret_cast<\w+\*>\s*\(\s*IAT_\w+", line)
            if m:
                pointers.add(m.group(1))
        allowed = bodies(lines, GAME_SIDE.get(f, set())) if GAME_SIDE.get(f) else set()
        for i, line in enumerate(lines):
            for p in pointers:
                if re.search(r"\b" + re.escape(p) + r"\s*\(", line) and i not in allowed:
                    failed.append(f"src\\LocoFix\\{f}:{i + 1} calls {p} (the game's import table) outside "
                                  f"{', '.join(sorted(GAME_SIDE.get(f, {'-'})))}")
        if pointers:
            print(f"note: {f} reads {', '.join(sorted(pointers))} from the game's import table - called only in "
                  f"{', '.join(sorted(GAME_SIDE.get(f, {'-'})))}")
    return failed


def hooked():
    text = open(os.path.join(SRC, "mods_key.cpp"), encoding="utf-8").read()
    return set(re.findall(r'\{"(\w+)", reinterpret_cast<void\*>', text))


def main():
    dll = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, "build", "LocoFix", "LocoFix.dll")
    if not os.path.isfile(dll):
        print(f"FAIL {dll} is not there - build it first (python tools\\build_locofix.py)")
        return 1
    table = hooked()
    failed = []
    names = imports(dll)
    for d in sorted({d for d, _, _ in names} - KNOWN_DLLS):
        failed.append(f"LocoFix.dll imports {d}, not in KNOWN_DLLS: see whether it reads files or settings its own "
                      "way, then add it (and its calls below)")
    imported = {n for _, n, _ in names}
    for d, n, kind in sorted(names):
        if n.startswith("#") and d in ORDINALS_OK:
            continue
        if TOUCHES.search(n) and n not in table and n not in ALLOWED:
            failed.append(f"LocoFix.dll imports {d} {n} ({kind}): it may read a file or a setting the mods' key does "
                          "not see - hook it in mods_key.cpp's table, or say in ALLOWED why it cannot change what the "
                          "making reads")
    for d, n, kind in sorted(names):
        if n in table and kind != "import":
            failed.append(f"LocoFix.dll delay-loads {d} {n}: the hooks are put into the import table only - it would go "
                          "past the key; import it normally")
    failed += past_the_hooks(table)
    for f in MAKING:
        code = "\n".join(code_of(f))
        if re.search(r"\b(_w)?getenv\s*\(|_dupenv_s|_wdupenv_s", code):
            failed.append(f"src\\LocoFix\\{f} calls getenv, which reads the C runtime's copy of the environment - no "
                          "import the key sees: use GetEnvironmentVariable (hooked)")
    for n in sorted(table - imported):
        print(f"note: the hook table's {n} is not imported by this build (nothing to hook)")
    for line in failed:
        print("FAIL " + line)
    n = len({name for _, name, kind in names if kind == "import"} & table)
    print(f"{len(names)} imports, {n} hooked by the mods' key (LocoFix.log: \"mods' key: {n} of ...\"): "
          + ("FAILED" if failed else "all seen or allowed"))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
