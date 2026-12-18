// The disk's part of a write of a map's script (script_safety.cpp; the path's own rules are script_paths.h). No game
// memory here, so tools/test_script_safety.cpp tests it on the host and in CI with a real junction and hard link.
//
// Every judgement is made on an open handle, and the handles are held until the engine's own open of the file, so
// nothing can be swapped between the check and the write:
//  1. the folder is opened as itself (FILE_FLAG_OPEN_REPARSE_POINT: a junction is seen, not followed) and held without
//     FILE_SHARE_DELETE - it cannot be renamed, removed or replaced while held; it must be a folder, no reparse point,
//     and its final path (every junction or link above it followed) the folder named inside the game's folder;
//  2. a file there already is opened as itself the same way, judged - a plain file, its final path its own name, and
//     no second name where the file system counts them - and removed through that very handle;
//  3. the file is made anew (CREATE_NEW: nothing that appeared in between is taken) as itself, judged again, and held
//     with read and write shared, so the engine's fopen of the same absolute path opens that file and no other.
// Why the old file is removed and not written over (seen in the test rig, 2026-12-17): the rig's folder of game copies
// answered 1 for the links of a file that had two names (fsutil hardlink list: "the request is not supported"), and
// the hard link's other file beside the exe was written through. FCreate truncates the file anyway; a new file gives
// the script the same, and the other name keeps its content whatever the file system counts.
#pragma once

#include <windows.h>

#include <cstdio>
#include <string>

#include "script_paths.h"

namespace script_disk {

// What an open handle says: a folder, a reparse point, its count of names, its final path (lower case, no "\\?\").
struct Judged {
    bool ok = false, folder = false, reparse = false;
    DWORD links = 0, attributes = 0, error = 0;
    std::string path;
    std::string said() const {   // the numbers, for LocoFix.log
        char t[160];
        std::snprintf(t, sizeof t, "attributes 0x%lx, links %lu", attributes, links);
        return std::string(t) + (ok ? ", final " + path : ", NOT looked at, error " + std::to_string(error));
    }
};

inline Judged judge(HANDLE h) {
    Judged j;
    FILE_ATTRIBUTE_TAG_INFO tag{};
    FILE_STANDARD_INFO standard{};
    char buffer[1024];
    if (!GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof tag) ||
        !GetFileInformationByHandleEx(h, FileStandardInfo, &standard, sizeof standard)) {
        j.error = GetLastError();
        return j;
    }
    j.attributes = tag.FileAttributes;
    j.folder = (tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    j.reparse = (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    j.links = standard.NumberOfLinks;
    const DWORD n = GetFinalPathNameByHandleA(h, buffer, sizeof buffer, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (n == 0 || n >= sizeof buffer) {
        j.error = GetLastError();
        return j;
    }
    std::string p(buffer, n);
    if (p.compare(0, 8, "\\\\?\\UNC\\") == 0) p = "\\\\" + p.substr(8);
    else if (p.compare(0, 4, "\\\\?\\") == 0) p = p.substr(4);
    while (!p.empty() && p.back() == '\\') p.pop_back();
    j.path = script_paths::lower(p);
    j.ok = true;
    return j;
}

// The game's folder (with or without its '\' at the end) as the disk names it, "" when it cannot be looked at.
inline std::string final_folder(std::string game) {
    while (!game.empty() && (game.back() == '\\' || game.back() == '/')) game.pop_back();
    const HANDLE h = CreateFileA(game.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    const Judged j = judge(h);
    CloseHandle(h);
    return j.ok ? j.path : "";
}

// The handles of a write made ready: held until the engine has opened the file (the destructor lets them go).
struct Hold {
    HANDLE folder = INVALID_HANDLE_VALUE, file = INVALID_HANDLE_VALUE;
    std::string path;     // the file's absolute path, as checked: what the engine is to open
    std::string said;     // what the handles said, for LocoFix.log
    Hold() = default;
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;
    ~Hold() {
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        if (folder != INVALID_HANDLE_VALUE) CloseHandle(folder);
    }
};

// Makes `w` (a path script_paths::write_rule allowed) ready to be written in the game's folder `game` (its '\' at the
// end): steps 1-3 above. False, with `why`, when the disk does not let it. `count_links` false is for the test of a
// file system that counts no links (the removal alone must keep the other name's file then).
inline bool prepare_write(const std::string& game, const script_paths::Write& w, Hold& hold, std::string& why, bool count_links = true) {
    const std::string root = final_folder(game);
    if (root.empty()) {
        why = "the game's folder could not be looked at";
        return false;
    }
    const DWORD shared = FILE_SHARE_READ | FILE_SHARE_WRITE;   // never FILE_SHARE_DELETE: no rename, no removal while held
    hold.folder = CreateFileA((game + w.parent).c_str(), FILE_READ_ATTRIBUTES, shared, nullptr, OPEN_EXISTING,
                              FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (hold.folder == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        why = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? "its folder is not there"
                                                                     : "its folder could not be opened (error " + std::to_string(e) + ")";
        return false;
    }
    const Judged folder = judge(hold.folder);
    hold.said = "folder " + folder.said();
    if (!folder.ok || !folder.folder || folder.reparse || folder.path != root + "\\" + w.parent) {
        why = !folder.ok ? "its folder could not be looked at" : !folder.folder ? "its folder is no folder"
              : folder.reparse ? "its folder is a junction or a link" : "its folder leads elsewhere (" + folder.path + ")";
        return false;
    }
    hold.path = game + w.given;
    const std::string expected = root + "\\" + w.normal;
    // a file there already: judged as itself and removed through that handle
    const HANDLE old = CreateFileA(hold.path.c_str(), DELETE | FILE_READ_ATTRIBUTES, shared | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                   FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (old != INVALID_HANDLE_VALUE) {
        const Judged j = judge(old);
        hold.said += "; the file there " + j.said();
        std::string not_it;
        if (!j.ok) not_it = "the file there could not be looked at";
        else if (j.folder) not_it = "it is a folder";
        else if (j.reparse) not_it = "the file there is a link";
        else if (j.path != expected) not_it = "the file there is another (" + j.path + ")";
        else if (count_links && j.links > 1) not_it = "the file there has other names (" + std::to_string(j.links) + " hard links)";
        FILE_DISPOSITION_INFO remove{TRUE};
        if (not_it.empty() && !SetFileInformationByHandle(old, FileDispositionInfo, &remove, sizeof remove))
            not_it = "the file there could not be replaced (error " + std::to_string(GetLastError()) + ")";
        CloseHandle(old);
        if (!not_it.empty()) {
            why = not_it;
            return false;
        }
    } else if (GetLastError() != ERROR_FILE_NOT_FOUND) {
        why = "the file there could not be opened (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    // the file anew, judged, held for the engine's open
    hold.file = CreateFileA(hold.path.c_str(), GENERIC_READ | GENERIC_WRITE, shared, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (hold.file == INVALID_HANDLE_VALUE) {
        why = "the file could not be made (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    const Judged made = judge(hold.file);
    hold.said += "; the new file " + made.said();
    if (!made.ok || made.folder || made.reparse || made.links != 1 || made.path != expected) {
        why = "the new file is not the one named (" + made.said() + ")";
        return false;
    }
    return true;
}

}  // namespace script_disk
