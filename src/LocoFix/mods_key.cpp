// mods_key.h: the key of the mods' made pictures (changes.md 593).
#include "mods_key.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

#include "patch.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace mods_key {
namespace {

constexpr char HEAD[] = "OpenLocoland mods key 1";
constexpr char KEY[] = "mods\\.merged\\cache\\key.txt";

struct Noted {
    char kind;          // F a file opened to read, W opened to write, A its attributes asked, L a folder listed, S a setting
    std::string path;   // UTF-8 as given; a setting: what was asked
    std::string then;   // F: its size and time at the open ("-" not opened); A: what it was at the call (probe_state)
};
std::vector<Noted> g_noted;
volatile DWORD g_thread = 0;   // the thread whose calls are noted, 0 when none

bool noting() { return g_thread != 0 && GetCurrentThreadId() == g_thread; }

std::string utf8(const wchar_t* w) {
    if (!w) return "?";
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    return s;
}
std::wstring wide(const char* s, UINT page) {
    if (!s) return L"";
    const int n = MultiByteToWideChar(page, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(page, 0, s, -1, &w[0], n);
    return w;
}
std::string utf8(const char* a) { return a ? utf8(wide(a, CP_ACP).c_str()) : "?"; }
std::wstring wide(const std::string& u8) { return wide(u8.c_str(), CP_UTF8); }

void note(char kind, std::string path) { g_noted.push_back({kind, std::move(path), std::string()}); }
std::string probe_state(const std::string& path);
std::string size_and_time(const std::string& path);
// A file asked about: noted with what it was at the call, so one that comes or goes while the pictures are made is seen.
void note_probe(std::string path) {
    std::string then = probe_state(path);
    g_noted.push_back({'A', std::move(path), std::move(then)});
}
std::string time_of(const FILETIME& t);
// A file opened to read: noted with its size and time at the open (from the handle, or "-"), so one replaced while the
// pictures are made - by a newer file or an older one - is seen at the key's writing.
void note_read(std::string path, HANDLE h) {
    std::string then = "-";
    BY_HANDLE_FILE_INFORMATION i{};
    if (h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &i))
        then = (i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? "d"   // as file_state says of a folder
             : std::to_string((static_cast<uint64_t>(i.nFileSizeHigh) << 32) | i.nFileSizeLow) + " " + time_of(i.ftLastWriteTime);
    g_noted.push_back({'F', std::move(path), std::move(then)});
}
// The hooks that note after the real call keep the real call's last error for their caller.
struct KeepError {
    DWORD e = GetLastError();
    ~KeepError() { SetLastError(e); }
};
bool writes(DWORD access, DWORD disposition) {
    return (access & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA)) || disposition == CREATE_ALWAYS ||
           disposition == CREATE_NEW || disposition == OPEN_ALWAYS || disposition == TRUNCATE_EXISTING;
}

// ---- the hooks: LocoFix.dll's own imports; each notes on the noting thread and calls the real one ----
using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using CreateFileW_t = HANDLE(WINAPI*)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using CreateFile2_t = HANDLE(WINAPI*)(LPCWSTR, DWORD, DWORD, DWORD, LPCREATEFILE2_EXTENDED_PARAMETERS);
using AttributesA_t = DWORD(WINAPI*)(LPCSTR);
using AttributesW_t = DWORD(WINAPI*)(LPCWSTR);
using AttributesExA_t = BOOL(WINAPI*)(LPCSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
using AttributesExW_t = BOOL(WINAPI*)(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
using FindA_t = HANDLE(WINAPI*)(LPCSTR, LPWIN32_FIND_DATAA);
using FindW_t = HANDLE(WINAPI*)(LPCWSTR, LPWIN32_FIND_DATAW);
using FindExA_t = HANDLE(WINAPI*)(LPCSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD);
using FindExW_t = HANDLE(WINAPI*)(LPCWSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD);
using RegQueryA_t = LSTATUS(WINAPI*)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
using RegQueryW_t = LSTATUS(WINAPI*)(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
using RegGetA_t = LSTATUS(WINAPI*)(HKEY, LPCSTR, LPCSTR, DWORD, LPDWORD, PVOID, LPDWORD);
using RegGetW_t = LSTATUS(WINAPI*)(HKEY, LPCWSTR, LPCWSTR, DWORD, LPDWORD, PVOID, LPDWORD);
using ProfileStringA_t = DWORD(WINAPI*)(LPCSTR, LPCSTR, LPCSTR, LPSTR, DWORD, LPCSTR);
using ProfileStringW_t = DWORD(WINAPI*)(LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, DWORD, LPCWSTR);
using ProfileIntA_t = UINT(WINAPI*)(LPCSTR, LPCSTR, INT, LPCSTR);
using ProfileIntW_t = UINT(WINAPI*)(LPCWSTR, LPCWSTR, INT, LPCWSTR);
using RegEnumA_t = LSTATUS(WINAPI*)(HKEY, DWORD, LPSTR, LPDWORD, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
using RegEnumW_t = LSTATUS(WINAPI*)(HKEY, DWORD, LPWSTR, LPDWORD, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
using CopyA_t = BOOL(WINAPI*)(LPCSTR, LPCSTR, BOOL);
using CopyW_t = BOOL(WINAPI*)(LPCWSTR, LPCWSTR, BOOL);
using EnvA_t = DWORD(WINAPI*)(LPCSTR, LPSTR, DWORD);
using EnvW_t = DWORD(WINAPI*)(LPCWSTR, LPWSTR, DWORD);
using PathW_t = DWORD(WINAPI*)(LPCWSTR, LPWSTR, DWORD);

CreateFileA_t r_create_a = &CreateFileA;
CreateFileW_t r_create_w = &CreateFileW;
CreateFile2_t r_create_2 = &CreateFile2;
AttributesA_t r_attr_a = &GetFileAttributesA;
AttributesW_t r_attr_w = &GetFileAttributesW;
AttributesExA_t r_attr_ex_a = &GetFileAttributesExA;
AttributesExW_t r_attr_ex_w = &GetFileAttributesExW;
FindA_t r_find_a = &FindFirstFileA;
FindW_t r_find_w = &FindFirstFileW;
FindExA_t r_find_ex_a = &FindFirstFileExA;
FindExW_t r_find_ex_w = &FindFirstFileExW;
RegQueryA_t r_reg_query_a = &RegQueryValueExA;
RegQueryW_t r_reg_query_w = &RegQueryValueExW;
RegGetA_t r_reg_get_a = &RegGetValueA;
RegGetW_t r_reg_get_w = &RegGetValueW;
ProfileStringA_t r_profile_a = &GetPrivateProfileStringA;
ProfileStringW_t r_profile_w = &GetPrivateProfileStringW;
ProfileIntA_t r_profile_int_a = &GetPrivateProfileIntA;
ProfileIntW_t r_profile_int_w = &GetPrivateProfileIntW;
RegEnumA_t r_reg_enum_a = &RegEnumValueA;
RegEnumW_t r_reg_enum_w = &RegEnumValueW;
CopyA_t r_copy_a = &CopyFileA;
CopyW_t r_copy_w = &CopyFileW;
EnvA_t r_env_a = &GetEnvironmentVariableA;
EnvW_t r_env_w = &GetEnvironmentVariableW;
PathW_t r_long_w = &GetLongPathNameW;
PathW_t r_short_w = &GetShortPathNameW;

HANDLE WINAPI create_a(LPCSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t) {
    const HANDLE h = r_create_a(n, a, s, sa, d, f, t);
    if (noting()) {
        KeepError keep;
        if (writes(a, d)) note('W', utf8(n));
        else note_read(utf8(n), h);
    }
    return h;
}
HANDLE WINAPI create_w(LPCWSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t) {
    const HANDLE h = r_create_w(n, a, s, sa, d, f, t);
    if (noting()) {
        KeepError keep;
        if (writes(a, d)) note('W', utf8(n));
        else note_read(utf8(n), h);
    }
    return h;
}
HANDLE WINAPI create_2(LPCWSTR n, DWORD a, DWORD s, DWORD d, LPCREATEFILE2_EXTENDED_PARAMETERS p) {
    const HANDLE h = r_create_2(n, a, s, d, p);
    if (noting()) {
        KeepError keep;
        if (writes(a, d)) note('W', utf8(n));
        else note_read(utf8(n), h);
    }
    return h;
}
DWORD WINAPI attr_a(LPCSTR n) {
    const auto r = r_attr_a(n);
    if (noting()) {
        KeepError keep;
        note_probe(utf8(n));
    }
    return r;
}
DWORD WINAPI attr_w(LPCWSTR n) {
    const auto r = r_attr_w(n);
    if (noting()) {
        KeepError keep;
        note_probe(utf8(n));
    }
    return r;
}
BOOL WINAPI attr_ex_a(LPCSTR n, GET_FILEEX_INFO_LEVELS l, LPVOID i) {
    const auto r = r_attr_ex_a(n, l, i);
    if (noting()) {
        KeepError keep;
        note_probe(utf8(n));
    }
    return r;
}
BOOL WINAPI attr_ex_w(LPCWSTR n, GET_FILEEX_INFO_LEVELS l, LPVOID i) {
    const auto r = r_attr_ex_w(n, l, i);
    if (noting()) {
        KeepError keep;
        note_probe(utf8(n));
    }
    return r;
}
HANDLE WINAPI find_a(LPCSTR n, LPWIN32_FIND_DATAA d) {
    if (noting()) note('L', utf8(n));
    return r_find_a(n, d);
}
HANDLE WINAPI find_w(LPCWSTR n, LPWIN32_FIND_DATAW d) {
    if (noting()) note('L', utf8(n));
    return r_find_w(n, d);
}
HANDLE WINAPI find_ex_a(LPCSTR n, FINDEX_INFO_LEVELS l, LPVOID d, FINDEX_SEARCH_OPS o, LPVOID f, DWORD x) {
    if (noting()) note('L', utf8(n));
    return r_find_ex_a(n, l, d, o, f, x);
}
HANDLE WINAPI find_ex_w(LPCWSTR n, FINDEX_INFO_LEVELS l, LPVOID d, FINDEX_SEARCH_OPS o, LPVOID f, DWORD x) {
    if (noting()) note('L', utf8(n));
    return r_find_ex_w(n, l, d, o, f, x);
}
LSTATUS WINAPI reg_query_a(HKEY k, LPCSTR n, LPDWORD r, LPDWORD t, LPBYTE d, LPDWORD c) {
    if (noting()) note('S', "registry " + utf8(n ? n : ""));
    return r_reg_query_a(k, n, r, t, d, c);
}
LSTATUS WINAPI reg_query_w(HKEY k, LPCWSTR n, LPDWORD r, LPDWORD t, LPBYTE d, LPDWORD c) {
    if (noting()) note('S', "registry " + utf8(n ? n : L""));
    return r_reg_query_w(k, n, r, t, d, c);
}
LSTATUS WINAPI reg_get_a(HKEY k, LPCSTR s, LPCSTR n, DWORD f, LPDWORD t, PVOID d, LPDWORD c) {
    if (noting()) note('S', "registry " + utf8(s ? s : "") + "\\" + utf8(n ? n : ""));
    return r_reg_get_a(k, s, n, f, t, d, c);
}
LSTATUS WINAPI reg_get_w(HKEY k, LPCWSTR s, LPCWSTR n, DWORD f, LPDWORD t, PVOID d, LPDWORD c) {
    if (noting()) note('S', "registry " + utf8(s ? s : L"") + "\\" + utf8(n ? n : L""));
    return r_reg_get_w(k, s, n, f, t, d, c);
}
DWORD WINAPI profile_a(LPCSTR a, LPCSTR k, LPCSTR d, LPSTR r, DWORD n, LPCSTR f) {
    if (noting()) note('S', utf8(f ? f : "win.ini") + " [" + utf8(a ? a : "") + "] " + utf8(k ? k : ""));
    return r_profile_a(a, k, d, r, n, f);
}
DWORD WINAPI profile_w(LPCWSTR a, LPCWSTR k, LPCWSTR d, LPWSTR r, DWORD n, LPCWSTR f) {
    if (noting()) note('S', utf8(f ? f : L"win.ini") + " [" + utf8(a ? a : L"") + "] " + utf8(k ? k : L""));
    return r_profile_w(a, k, d, r, n, f);
}
UINT WINAPI profile_int_a(LPCSTR a, LPCSTR k, INT d, LPCSTR f) {
    if (noting()) note('S', utf8(f ? f : "win.ini") + " [" + utf8(a ? a : "") + "] " + utf8(k ? k : ""));
    return r_profile_int_a(a, k, d, f);
}
UINT WINAPI profile_int_w(LPCWSTR a, LPCWSTR k, INT d, LPCWSTR f) {
    if (noting()) note('S', utf8(f ? f : L"win.ini") + " [" + utf8(a ? a : L"") + "] " + utf8(k ? k : L""));
    return r_profile_int_w(a, k, d, f);
}

LSTATUS WINAPI reg_enum_a(HKEY k, DWORD i, LPSTR n, LPDWORD nc, LPDWORD r, LPDWORD t, LPBYTE d, LPDWORD c) {
    if (noting()) note('S', "registry values listed");
    return r_reg_enum_a(k, i, n, nc, r, t, d, c);
}
LSTATUS WINAPI reg_enum_w(HKEY k, DWORD i, LPWSTR n, LPDWORD nc, LPDWORD r, LPDWORD t, LPBYTE d, LPDWORD c) {
    if (noting()) note('S', "registry values listed");
    return r_reg_enum_w(k, i, n, nc, r, t, d, c);
}
BOOL WINAPI copy_a(LPCSTR from, LPCSTR to, BOOL fail) {
    if (noting()) {   // the source's size and time before the copy reads it
        g_noted.push_back({'F', utf8(from), size_and_time(utf8(from))});
        note('W', utf8(to));
    }
    return r_copy_a(from, to, fail);
}
BOOL WINAPI copy_w(LPCWSTR from, LPCWSTR to, BOOL fail) {
    if (noting()) {
        g_noted.push_back({'F', utf8(from), size_and_time(utf8(from))});
        note('W', utf8(to));
    }
    return r_copy_w(from, to, fail);
}
// An environment variable read while the pictures are made: kept in the key by its value.
DWORD WINAPI env_a(LPCSTR n, LPSTR b, DWORD s) {
    if (noting()) note('E', utf8(n));
    return r_env_a(n, b, s);
}
DWORD WINAPI env_w(LPCWSTR n, LPWSTR b, DWORD s) {
    if (noting()) note('E', utf8(n));
    return r_env_w(n, b, s);
}
DWORD WINAPI long_w(LPCWSTR n, LPWSTR b, DWORD s) {   // fails for a file that is not there: a probe
    const auto r = r_long_w(n, b, s);
    if (noting()) {
        KeepError keep;
        note_probe(utf8(n));
    }
    return r;
}
DWORD WINAPI short_w(LPCWSTR n, LPWSTR b, DWORD s) {
    const auto r = r_short_w(n, b, s);
    if (noting()) {
        KeepError keep;
        note_probe(utf8(n));
    }
    return r;
}

// ---- what a noted thing is now ----
std::string full(const std::string& path) {
    wchar_t buffer[MAX_PATH * 2];
    const DWORD n = GetFullPathNameW(wide(path).c_str(), MAX_PATH * 2, buffer, nullptr);
    return n > 0 && n < MAX_PATH * 2 ? utf8(buffer) : path;
}
std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}
std::string time_of(const FILETIME& t) { return hex((static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime); }

// A file read: its size, time and bytes' hash; "-" when it cannot be opened, "d" a folder.
std::string file_state(const std::string& path) {
    const HANDLE h = r_create_w(wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "-";
    BY_HANDLE_FILE_INFORMATION i{};
    std::string state = "-";
    if (GetFileInformationByHandle(h, &i)) {
        if (i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            state = "d";
        } else {
            static std::vector<char> buffer(1 << 20);
            uint64_t v = 1469598103934665603ull;
            DWORD got = 0;
            bool ok = true;
            for (;;) {
                ok = ReadFile(h, buffer.data(), static_cast<DWORD>(buffer.size()), &got, nullptr) != 0;
                if (!ok || !got) break;
                v = hash(buffer.data(), got, v);
            }
            const uint64_t size = (static_cast<uint64_t>(i.nFileSizeHigh) << 32) | i.nFileSizeLow;
            state = ok ? std::to_string(size) + " " + time_of(i.ftLastWriteTime) + " " + hex(v) : "-";
        }
    }
    CloseHandle(h);
    return state;
}
// A file asked about: there or not, a folder or a file (r_attr_w: the real call, never noted).
std::string probe_state(const std::string& path) {
    const DWORD a = r_attr_w(wide(path).c_str());
    return a == INVALID_FILE_ATTRIBUTES ? "-" : (a & FILE_ATTRIBUTE_DIRECTORY) ? "d" : "f";
}
// A file's size and time ("-" when it is not there or a folder): an output's state, and a read file's at its open.
std::string size_and_time(const std::string& path) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!r_attr_ex_w(wide(path).c_str(), GetFileExInfoStandard, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return "-";
    const uint64_t size = (static_cast<uint64_t>(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
    return std::to_string(size) + " " + time_of(d.ftLastWriteTime);
}
// An output: its size and time, "-" when it is not there.
std::string output_state(const std::string& path) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!r_attr_ex_w(wide(path).c_str(), GetFileExInfoStandard, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return "-";
    const uint64_t size = (static_cast<uint64_t>(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
    return std::to_string(size) + " " + time_of(d.ftLastWriteTime);
}
// An environment variable: its value, "-" when it is not set.
std::string env_state(const std::string& name) {
    wchar_t buffer[1024];
    const DWORD n = r_env_w(wide(name).c_str(), buffer, 1024);
    return !n ? "-" : n < 1024 ? "=" + utf8(buffer) : "long";
}

// A path as the key keeps it: relative to the game folder when inside it (no player's folder name in the key, and a
// game folder moved is no reason to make the pictures again), else whole.
std::string game_folder_u8() { return utf8(patch::game_folder().c_str()); }
std::string stored(const std::string& path) {
    const std::string folder = game_folder_u8();
    return lower(path).compare(0, folder.size(), lower(folder)) == 0 ? path.substr(folder.size()) : path;
}
std::string resolved(const std::string& kept) {
    const bool whole = kept.size() > 1 && (kept[1] == ':' || (kept[0] == '\\' && kept[1] == '\\'));
    return whole ? kept : game_folder_u8() + kept;
}

// What a noted thing is now; `path` as kept (relative or whole), a name for 'E'.
std::string state_of(char kind, const std::string& path) {
    if (kind == 'E') return env_state(path);
    const std::string p = resolved(path);
    return kind == 'F' ? file_state(p) : kind == 'A' ? probe_state(p) : "?";
}

// ---- the key's text: tab-separated, a tab, a line's end and a backslash written as \t, \n and \\ ----
std::string escaped(const std::string& s) {
    std::string out;
    for (char c : s) out += c == '\t' ? "\\t" : c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\\' ? "\\\\" : std::string(1, c);
    return out;
}
std::string unescaped(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 == s.size()) {
            out += s[i];
            continue;
        }
        const char c = s[++i];
        out += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c;
    }
    return out;
}
std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> out;
    size_t from = 0;
    for (size_t tab; (tab = line.find('\t', from)) != std::string::npos; from = tab + 1) out.push_back(unescaped(line.substr(from, tab - from)));
    out.push_back(unescaped(line.substr(from)));
    return out;
}

std::string key_path() { return patch::game_folder() + KEY; }
bool output_path(const std::string& full_path) {
    const std::string l = lower(full_path), merged = lower(utf8((patch::game_folder() + "mods\\.merged\\").c_str()));
    return l.compare(0, merged.size(), merged) == 0;
}

void hook_imports() {
    struct Wanted {
        const char* name;
        void* hook;
        void** real;
    };
    const Wanted wanted[] = {
        {"CreateFileA", reinterpret_cast<void*>(&create_a), reinterpret_cast<void**>(&r_create_a)},
        {"CreateFileW", reinterpret_cast<void*>(&create_w), reinterpret_cast<void**>(&r_create_w)},
        {"CreateFile2", reinterpret_cast<void*>(&create_2), reinterpret_cast<void**>(&r_create_2)},
        {"GetFileAttributesA", reinterpret_cast<void*>(&attr_a), reinterpret_cast<void**>(&r_attr_a)},
        {"GetFileAttributesW", reinterpret_cast<void*>(&attr_w), reinterpret_cast<void**>(&r_attr_w)},
        {"GetFileAttributesExA", reinterpret_cast<void*>(&attr_ex_a), reinterpret_cast<void**>(&r_attr_ex_a)},
        {"GetFileAttributesExW", reinterpret_cast<void*>(&attr_ex_w), reinterpret_cast<void**>(&r_attr_ex_w)},
        {"FindFirstFileA", reinterpret_cast<void*>(&find_a), reinterpret_cast<void**>(&r_find_a)},
        {"FindFirstFileW", reinterpret_cast<void*>(&find_w), reinterpret_cast<void**>(&r_find_w)},
        {"FindFirstFileExA", reinterpret_cast<void*>(&find_ex_a), reinterpret_cast<void**>(&r_find_ex_a)},
        {"FindFirstFileExW", reinterpret_cast<void*>(&find_ex_w), reinterpret_cast<void**>(&r_find_ex_w)},
        {"RegQueryValueExA", reinterpret_cast<void*>(&reg_query_a), reinterpret_cast<void**>(&r_reg_query_a)},
        {"RegQueryValueExW", reinterpret_cast<void*>(&reg_query_w), reinterpret_cast<void**>(&r_reg_query_w)},
        {"RegGetValueA", reinterpret_cast<void*>(&reg_get_a), reinterpret_cast<void**>(&r_reg_get_a)},
        {"RegGetValueW", reinterpret_cast<void*>(&reg_get_w), reinterpret_cast<void**>(&r_reg_get_w)},
        {"GetPrivateProfileStringA", reinterpret_cast<void*>(&profile_a), reinterpret_cast<void**>(&r_profile_a)},
        {"GetPrivateProfileStringW", reinterpret_cast<void*>(&profile_w), reinterpret_cast<void**>(&r_profile_w)},
        {"GetPrivateProfileIntA", reinterpret_cast<void*>(&profile_int_a), reinterpret_cast<void**>(&r_profile_int_a)},
        {"GetPrivateProfileIntW", reinterpret_cast<void*>(&profile_int_w), reinterpret_cast<void**>(&r_profile_int_w)},
        {"RegEnumValueA", reinterpret_cast<void*>(&reg_enum_a), reinterpret_cast<void**>(&r_reg_enum_a)},
        {"RegEnumValueW", reinterpret_cast<void*>(&reg_enum_w), reinterpret_cast<void**>(&r_reg_enum_w)},
        {"CopyFileA", reinterpret_cast<void*>(&copy_a), reinterpret_cast<void**>(&r_copy_a)},
        {"CopyFileW", reinterpret_cast<void*>(&copy_w), reinterpret_cast<void**>(&r_copy_w)},
        {"GetEnvironmentVariableA", reinterpret_cast<void*>(&env_a), reinterpret_cast<void**>(&r_env_a)},
        {"GetEnvironmentVariableW", reinterpret_cast<void*>(&env_w), reinterpret_cast<void**>(&r_env_w)},
        {"GetLongPathNameW", reinterpret_cast<void*>(&long_w), reinterpret_cast<void**>(&r_long_w)},
        {"GetShortPathNameW", reinterpret_cast<void*>(&short_w), reinterpret_cast<void**>(&r_short_w)},
    };
    auto* base = reinterpret_cast<uint8_t*>(&__ImageBase);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + __ImageBase.e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return;
    int hooked = 0;
    for (auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        if (!d->OriginalFirstThunk) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++iat) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            const char* name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name;
            for (const Wanted& w : wanted) {
                if (std::strcmp(name, w.name) != 0) continue;
                *w.real = reinterpret_cast<void*>(iat->u1.Function);
                DWORD old = 0;
                if (VirtualProtect(&iat->u1.Function, sizeof iat->u1.Function, PAGE_READWRITE, &old)) {
                    iat->u1.Function = reinterpret_cast<uintptr_t>(w.hook);
                    VirtualProtect(&iat->u1.Function, sizeof iat->u1.Function, old, &old);
                    ++hooked;
                }
            }
        }
    }
    char test[4] = {};
    if (GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1') patch::log("mods' key: %d of LocoFix.dll's file and setting imports noted while the pictures are made", hooked);
}

}  // namespace

uint64_t hash(const void* data, size_t n, uint64_t h) {
    constexpr uint64_t PRIME = 1099511628211ull;
    const auto* b = static_cast<const uint8_t*>(data);
    uint64_t lane[4] = {h, h ^ 0x9e3779b97f4a7c15ull, h ^ 0xc2b2ae3d27d4eb4full, h ^ 0x165667b19e3779f9ull};
    for (; n >= 32; n -= 32, b += 32)
        for (int k = 0; k < 4; ++k) {
            uint64_t w;
            std::memcpy(&w, b + 8 * k, 8);
            lane[k] = ((lane[k] ^ w) * PRIME) ^ (lane[k] >> 31);
        }
    for (int k = 0; k < 4; ++k) h = (h ^ lane[k]) * PRIME;
    for (; n; --n, ++b) h = (h ^ *b) * PRIME;
    return h;
}

std::string hex(uint64_t v) {
    char s[20];
    std::snprintf(s, sizeof s, "%016llx", static_cast<unsigned long long>(v));
    return s;
}

std::string dll_hash() {
    wchar_t path[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), path, MAX_PATH * 2);
    if (!n || n >= MAX_PATH * 2) return "?";
    const std::string state = file_state(utf8(path));
    const size_t space = state.rfind(' ');
    return space == std::string::npos ? "?" : state.substr(space + 1);
}

std::string temporary(const std::string& path) { return path + "." + std::to_string(GetCurrentProcessId()) + ".new"; }

void install() { hook_imports(); }

void start() {
    g_noted.clear();

    g_thread = GetCurrentThreadId();
}

void stop() { g_thread = 0; }

void remove() { DeleteFileA(key_path().c_str()); }

std::string check(const Pairs& values, Pairs& kept, size_t& inputs) {
    kept.clear();
    inputs = 0;
    FILE* f = nullptr;
    if (fopen_s(&f, key_path().c_str(), "rb") != 0) f = nullptr;
    if (!f) return "no key yet (mods\\.merged\\cache\\key.txt)";
    std::string text;
    char buffer[65536];
    for (size_t got; (got = std::fread(buffer, 1, sizeof buffer, f)) > 0;) text.append(buffer, got);
    std::fclose(f);
    std::vector<std::string> lines;
    for (size_t from = 0, end; from < text.size(); from = end + 1) {
        end = text.find('\n', from);
        if (end == std::string::npos) end = text.size();
        lines.push_back(text.substr(from, end - from));
    }
    if (lines.empty() || lines.front() != HEAD) return "the key is of another kind";
    if (lines.back() != "end") return "the key is not whole";
    std::map<std::string, std::string> saved;
    for (const std::string& line : lines) {
        const std::vector<std::string> v = fields(line);
        if (v[0] == "value" && v.size() == 3) saved[v[1]] = v[2];
    }
    for (const auto& [name, value] : values) {
        const auto s = saved.find(name);
        if (s == saved.end()) return name + ": not in the key";
        if (s->second != value)
            return name + (value.size() > 24 || s->second.size() > 24 ? " differs" : ": " + s->second + " then, " + value + " now");
    }
    for (const std::string& line : lines) {   // the outputs first: cheap
        const std::vector<std::string> v = fields(line);
        if (v[0] != "out" || v.size() != 3) continue;
        const std::string now = output_state(resolved(v[1]));
        if (now != v[2]) return v[1] + (now == "-" ? " is not there" : " was changed after it was made");
    }
    for (const std::string& line : lines) {
        const std::vector<std::string> v = fields(line);
        if (v[0] == "keep" && v.size() == 3) kept.emplace_back(v[1], v[2]);
        if (v[0] != "in" || v.size() != 4 || v[1].size() != 1) continue;
        ++inputs;
        const std::string now = state_of(v[1][0], v[2]);
        if (now == v[3]) continue;
        kept.clear();
        if (v[1][0] == 'E') return "the environment's " + v[2] + " differs";
        if (v[1][0] == 'F' && now != "-" && v[3] != "-") {
            const auto part = [](const std::string& s, int k) {
                size_t from = 0;
                for (int i = 0; i < k; ++i) from = s.find(' ', from) + 1;
                return s.substr(from, s.find(' ', from) - from);
            };
            const char* which = part(now, 0) != part(v[3], 0) ? "its size" : part(now, 1) != part(v[3], 1) ? "its time" : "its bytes (same size and time)";
            return v[2] + " differs: " + which;
        }
        return v[2] + (now == "-" ? " is not there now" : v[3] == "-" ? " is there now" : " differs");
    }
    return "";
}

bool write(const Pairs& values, const Pairs& kept, std::string& why, size_t& inputs, size_t& outputs) {
    inputs = outputs = 0;
    std::map<std::pair<char, std::string>, std::string> ins;   // -> F, A: what it was at its first call
    std::map<std::string, std::string> outs;                    // lower -> as given
    for (const Noted& n : g_noted) {
        if (n.kind == 'S') {
            why = "a setting was read while they were made (" + n.path + ") - no key kept, they are made at every start";
            return false;
        }
        if (n.kind == 'L') {   // a listing of mods\ holds .merged's own time: it could never keep
            why = "a folder was listed while they were made (" + stored(full(n.path)) + ") - no key kept, they are made at every start";
            return false;
        }
        if (n.kind == 'E') {   // by its value
            ins.emplace(std::make_pair('E', n.path), std::string());
            continue;
        }
        const std::string whole = full(n.path);
        if (output_path(whole)) {
            if (n.kind == 'F' || n.kind == 'W') {
                const std::string l = lower(whole);
                if (l.size() > 4 && l.compare(l.size() - 4, 4, ".new") == 0) continue;   // the temporary, renamed
                outs[l] = stored(whole);
            }
            continue;
        }
        if (n.kind == 'W') continue;   // a log, not ours
        const auto [at, fresh] = ins.emplace(std::make_pair(n.kind, stored(whole)), n.then);
        if (!fresh && at->second != n.then) {   // read twice, different between
            why = at->first.second + " was changed while they were made - no key kept, they are made again at the next start";
            return false;
        }
    }
    std::string text = std::string(HEAD) + "\n";
    for (const auto& [name, value] : values) text += "value\t" + escaped(name) + "\t" + escaped(value) + "\n";
    for (const auto& [l, path] : outs) {
        text += "out\t" + escaped(path) + "\t" + output_state(resolved(path)) + "\n";
        ++outputs;
    }
    for (const auto& [in, then] : ins) {
        const char kind = in.first;
        const std::string& path = in.second;
        const std::string now = state_of(kind, path);
        // changed while the pictures were made (its size or time now not those at the read, newer or older; there
        // then and not now, or the other way): they may hold its state before, and a key of its state now would say
        // "kept" at the next start. A change that keeps both size and time between the read and now is not seen.
        bool changed = kind == 'A' && now != then;
        if (kind == 'F') changed = now.substr(0, now.rfind(' ')) != then && !(now == "-" && then == "-");
        if (changed) {
            why = path + " was changed while they were made - no key kept, they are made again at the next start";
            return false;
        }
        text += std::string("in\t") + kind + "\t" + escaped(path) + "\t" + now + "\n";
        ++inputs;
    }
    for (const auto& [tag, line] : kept) text += "keep\t" + escaped(tag) + "\t" + escaped(line) + "\n";
    text += "end\n";
    const std::string path = key_path(), temp = temporary(path);
    CreateDirectoryA((patch::game_folder() + "mods\\.merged\\cache").c_str(), nullptr);
    FILE* f = nullptr;
    if (fopen_s(&f, temp.c_str(), "wb") != 0) f = nullptr;
    const bool written = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f && std::fclose(f) != 0) why = "mods\\.merged\\cache\\key.txt could not be written";
    if (!written || !why.empty() || !MoveFileExA(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(temp.c_str());
        why = "mods\\.merged\\cache\\key.txt could not be written";
        return false;
    }
    return true;
}

}  // namespace mods_key
