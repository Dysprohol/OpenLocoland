// What a problem report needs, and nothing private.
//
// A player on Discord (2026-11-27, an AMD Radeon RX 580) had white textures; his logs could not tell
// which copy of the game, which card and driver, which settings. So:
//
// - LocoFix.log begins with a summary (summary_lines, written once at the start, before the exe is
//   looked at and before LocoFix asks for DPI awareness): OpenLocoland's version; the edition of the game
//   as the build recognised it (logs\edition.txt, written by build.py and Setup - tools/edition_id.py: an
//   edition we know, or "unknown copy - nearest ..., N files not recognised"); Windows' version and build;
//   the processor; the memory; every display adapter with its vendor, device, driver version and video
//   memory (the kernel's list, which DXGI sees too; software ones left out); the DDRAW.dll the exe's import loaded
//   (Windows' own unless one lies beside the exe) with its version, the drawing layers in draw\ (a dgVoodoo.conf's
//   settings: OutputAPI, ScalingMode...) and the launcher's Graphics choice (which layer drew is draw_gateway.cpp's
//   "drawing layer:" line, which Direct3D options.cpp's "graphics: drawn through" line, once a level
//   loads); the primary monitor's size and the Windows scale; the game mode of the last start
//   (ScreenX, ScreenY, BPP, FullScreen), the interface scale, the minimap size and the language.
// - Paths under the user's own folder are written <user> (mask_user, in patch::log itself, so every line
//   of LocoFix.log; the user's name where it is a folder of a path too), and every line the engine writes
//   to error.log too: Log_Write (0x426080, the one writer of error.log - Log_Construct's header with the
//   exe's path, the VID converter's temporary files under %TEMP%, Log_Error's and Log_Fatal's lines) is
//   replaced by ours, which formats the line, masks it and hands it to the engine's as "%s" - at most
//   1000 characters, where the engine's own 1024-byte buffer had no limit. The surfaces the game cannot
//   make or lock are in surface_log.cpp.
// - The launcher gets "Report a problem" at the left of OK and Cancel: it writes a zip to the desktop
//   (OpenLocoland-report-<date>.zip: LocoFix.log, the previous run's LocoFix-previous.log, a crash's
//   LocoFix-crash.log, a second game's LocoFix-2.log ..., error.log and the dated error logs newer than it (this run's, a
//   crashed run's), Setup's install.log, edition.txt,
//   edition-report.tsv, maps-moved.txt (maps_move.cpp), the mods' mods.txt and summary.txt - the summary as it is now; every text with the user's folder
//   masked; no game file, no save, no map), asks whether to open GitHub's page for a new issue and then opens
//   the zip's folder with the zip selected (an Explorer window opened first hid the question); the page's text is filled
//   with the version, the edition, Windows' build and the display adapters - no name, no path. Nothing is sent by itself:
//   the player attaches the zip.
// - After a crash (the previous run's LocoFix.log has crash_log.cpp's "not handled - the game ends"
//   line: locofix.cpp keeps that log as LocoFix-crash.log) the launcher of the next start offers the
//   same once.
#include "patch.h"
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <vector>

std::wstring launcher_text(const char* key, const wchar_t* fallback);   // language.cpp
void add_launcher_relabel(void (*relabel)(HWND dialog));                // language.cpp
std::string language_code();                                            // language.cpp
bool crashed_last_run();                                                // locofix.cpp
std::string mp_files_report();                                          // mp_files.cpp: what a match compares, as this copy has it

namespace {

constexpr uintptr_t IAT_DialogBoxParamA = 0x4751ac;
constexpr uintptr_t LOG_WRITE = 0x426080;   // Log_Write(log, format, ...), cdecl: every line of error.log
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland";   // RegPath in Locoland.cfg
constexpr char REG_PLAYERS[] = "SOFTWARE\\Gromada\\Locoland\\Players";
constexpr wchar_t NEW_ISSUE_URL[] = L"https://github.com/Dysprohol/OpenLocoland/issues/new";
constexpr int ID_REPORT = 1140;
constexpr int ID_FOLDER = 1141;   // "Game folder" beside it: the game's folder in Explorer (maps, mods, music)
constexpr UINT WM_REPORT_PLACE = WM_APP + 44;   // posted at WM_INITDIALOG: every row is placed by then
constexpr UINT_PTR TIMER_OFFER = 0x5C3D;       // the question after a crash, once the launcher shows
constexpr size_t MAX_FILE_BYTES = 4u << 20;     // a bigger log goes into the zip as its last 4 MB

// ---- the user's folder ----

struct Mask {
    std::vector<std::string> folders;   // the user's folder as bytes: ANSI and UTF-8, long, short and as set
    std::vector<std::string> names;     // the user's name, the same two ways
};

std::string narrow(const std::wstring& w, UINT codepage) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(codepage, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(codepage, 0, w.c_str(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

void add_unique(std::vector<std::string>& list, const std::string& s) {
    if (s.size() >= 2 && std::find(list.begin(), list.end(), s) == list.end()) list.push_back(s);
}

const Mask& mask() {
    static const Mask m = [] {
        Mask r;
        wchar_t profile[MAX_PATH] = {}, other[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH) && std::wcslen(profile) > 3) {
            std::vector<std::wstring> forms = {profile};
            if (GetLongPathNameW(profile, other, MAX_PATH)) forms.push_back(other);
            if (GetShortPathNameW(profile, other, MAX_PATH)) forms.push_back(other);
            for (std::wstring f : forms) {
                while (f.size() > 3 && (f.back() == L'\\' || f.back() == L'/')) f.pop_back();
                add_unique(r.folders, narrow(f, CP_ACP));
                add_unique(r.folders, narrow(f, CP_UTF8));
                const size_t slash = f.find_last_of(L"\\/");
                if (slash != std::wstring::npos) {
                    add_unique(r.names, narrow(f.substr(slash + 1), CP_ACP));
                    add_unique(r.names, narrow(f.substr(slash + 1), CP_UTF8));
                }
            }
        }
        if (GetEnvironmentVariableW(L"USERNAME", other, MAX_PATH)) {
            add_unique(r.names, narrow(other, CP_ACP));
            add_unique(r.names, narrow(other, CP_UTF8));
        }
        // the longest first: a short form is never left inside a long one
        auto longer = [](const std::string& a, const std::string& b) { return a.size() > b.size(); };
        std::sort(r.folders.begin(), r.folders.end(), longer);
        std::sort(r.names.begin(), r.names.end(), longer);
        return r;
    }();
    return m;
}

// Equal at `at`, ASCII letters in either case.
bool same_at(const std::string& text, size_t at, const std::string& part) {
    if (at + part.size() > text.size()) return false;
    for (size_t i = 0; i < part.size(); ++i) {
        unsigned char a = text[at + i], b = part[i];
        if (a < 0x80 && b < 0x80) {
            a = static_cast<unsigned char>(std::tolower(a));
            b = static_cast<unsigned char>(std::tolower(b));
        }
        if (a != b) return false;
    }
    return true;
}

bool path_end(char c) {
    return c == '\\' || c == '/' || c == '"' || c == '\'' || c == '\r' || c == '\n' || c == ')' || c == ']' || c == ',' ||
           c == ';' || c == '\0';
}

}  // namespace

namespace patch {

// `text` with the user's folder written <user>, and the user's name too where it is a folder of a path.
std::string mask_user(const std::string& text) {
    const Mask& m = mask();
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        bool done = false;
        for (const std::string& f : m.folders)
            if (same_at(text, i, f)) {
                out += "<user>";
                i += f.size();
                done = true;
                break;
            }
        if (!done && i > 0 && (text[i - 1] == '\\' || text[i - 1] == '/'))
            for (const std::string& n : m.names)
                if (same_at(text, i, n) && path_end(i + n.size() < text.size() ? text[i + n.size()] : '\0')) {
                    out += "<user>";
                    i += n.size();
                    done = true;
                    break;
                }
        if (!done) out += text[i++];
    }
    return out;
}

}  // namespace patch

namespace {

// ---- the summary ----

std::string format(const char* f, ...) {
    char buffer[1024];
    va_list a;
    va_start(a, f);
    std::vsnprintf(buffer, sizeof buffer, f, a);
    va_end(a);
    return buffer;
}

bool reg_dword(HKEY root, const char* path, const char* name, DWORD& value) {
    HKEY key;
    if (RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    DWORD size = sizeof value, type = 0;
    const LONG r = RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_DWORD;
}

// A text value (a DWORD written as its number), "" when there is none.
std::string reg_text(HKEY root, const char* path, const char* name) {
    HKEY key;
    if (RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return {};
    char text[512] = {};
    DWORD size = sizeof text - 1, type = 0;
    const LONG r = RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(text), &size);
    RegCloseKey(key);
    if (r != ERROR_SUCCESS) return {};
    if (type == REG_DWORD && size == 4) {
        DWORD v;
        std::memcpy(&v, text, 4);
        return std::to_string(v);
    }
    if (type != REG_SZ && type != REG_EXPAND_SZ) return {};
    std::string s = text;
    while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
    size_t a = s.find_first_not_of(' ');
    return a == std::string::npos ? std::string() : s.substr(a);
}

std::string read_file(const std::string& path, size_t limit = MAX_FILE_BYTES, bool* cut = nullptr) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return {};
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    const long from = size > static_cast<long>(limit) ? size - static_cast<long>(limit) : 0;
    if (cut) *cut = from > 0;
    std::fseek(f, from, SEEK_SET);
    std::string text(static_cast<size_t>(size - from), '\0');
    const size_t n = text.empty() ? 0 : std::fread(&text[0], 1, text.size(), f);
    text.resize(n);
    std::fclose(f);
    return text;
}

// logs\edition.txt: the build's line about the copy, and the edition's code ("unknown") under it
void read_edition(std::string& line, std::string& code) {
    const std::string text = read_file(patch::log_folder() + "edition.txt", 4096);
    const size_t end = text.find_first_of("\r\n");
    line = text.substr(0, end);
    code.clear();
    if (end != std::string::npos) {
        const size_t start = text.find_first_not_of("\r\n", end);
        if (start != std::string::npos) code = text.substr(start, text.find_first_of("\r\n", start) - start);
    }
}

struct Adapter {
    std::string name, driver;
    unsigned vendor = 0, device = 0;
    unsigned long long memory = 0;
    int screens = 0;
};

const char* vendor_name(unsigned id) {
    switch (id) {
    case 0x10DE: return "NVIDIA";
    case 0x1002: case 0x1022: return "AMD";
    case 0x8086: return "Intel";
    case 0x1414: return "Microsoft";
    case 0x5143: return "Qualcomm";
    case 0x15AD: return "VMware";
    case 0x80EE: return "VirtualBox";
    case 0x1AB8: return "Parallels";
    default: return "other";
    }
}

// The display adapters, through the kernel's graphics calls of gdi32 (D3DKMT, Windows 8 and later): they
// answer under the loader lock, where the summary is written - DXGI does not (a factory made in DllMain
// listed nothing in the test rig). The same adapters DXGI and so dgVoodoo see; software ones and those
// that cannot render left out. The structures are those of the SDK's d3dkmthk.h, which is a header of the
// driver kit: written here, the few fields used.
struct KmtAdapterInfo {
    UINT adapter;
    LUID luid;
    ULONG sources;
    BOOL move_regions;
};
struct KmtEnumAdapters2 {
    ULONG count;
    KmtAdapterInfo* adapters;
};
struct KmtQueryAdapterInfo {
    UINT adapter;
    UINT type;
    void* data;
    UINT size;
};
struct KmtRegistryInfo {
    WCHAR adapter[MAX_PATH], bios[MAX_PATH], dac[MAX_PATH], chip[MAX_PATH];
};
struct KmtDeviceIds {
    UINT index;   // in: the physical adapter
    UINT vendor, device, sub_vendor, sub_system, revision, bus;
};
struct KmtSegmentSize {
    ULONGLONG video, system, shared;
};
constexpr UINT KMT_SEGMENT_SIZE = 3, KMT_REGISTRY_INFO = 8, KMT_ADAPTER_TYPE = 15, KMT_UMD_VERSION = 18, KMT_DEVICE_IDS = 31;
constexpr UINT TYPE_RENDER = 1, TYPE_SOFTWARE = 4, TYPE_PARAVIRTUALIZED = 0x80;

std::vector<Adapter> adapters(int* left_out = nullptr) {
    std::vector<Adapter> out;
    HMODULE gdi = GetModuleHandleW(L"gdi32.dll");
    using Enum_t = LONG(APIENTRY*)(KmtEnumAdapters2*);
    using Query_t = LONG(APIENTRY*)(const KmtQueryAdapterInfo*);
    using Close_t = LONG(APIENTRY*)(const UINT*);
    auto enumerate = gdi ? reinterpret_cast<Enum_t>(GetProcAddress(gdi, "D3DKMTEnumAdapters2")) : nullptr;
    auto query = gdi ? reinterpret_cast<Query_t>(GetProcAddress(gdi, "D3DKMTQueryAdapterInfo")) : nullptr;
    auto close = gdi ? reinterpret_cast<Close_t>(GetProcAddress(gdi, "D3DKMTCloseAdapter")) : nullptr;
    if (!enumerate || !query || !close) return out;
    KmtEnumAdapters2 e = {};
    if (enumerate(&e) < 0 || e.count == 0) return out;
    std::vector<KmtAdapterInfo> list(e.count);
    e.adapters = list.data();
    if (enumerate(&e) < 0) return out;
    int skipped = 0;
    for (ULONG i = 0; i < e.count; ++i) {
        auto ask = [&](UINT type, void* data, UINT size) {
            const KmtQueryAdapterInfo q = {list[i].adapter, type, data, size};
            return query(&q) >= 0;
        };
        UINT type = 0;
        const bool typed = ask(KMT_ADAPTER_TYPE, &type, sizeof type);
        if (typed && (!(type & TYPE_RENDER) || (type & TYPE_SOFTWARE))) {
            ++skipped;
        } else {
            Adapter x;
            static KmtRegistryInfo info;   // 2 KB: not on DllMain's stack
            std::memset(&info, 0, sizeof info);
            x.name = ask(KMT_REGISTRY_INFO, &info, sizeof info) && info.adapter[0] ? narrow(info.adapter, CP_ACP) : "?";
            if (typed && (type & TYPE_PARAVIRTUALIZED)) x.name += " (paravirtualized)";
            KmtDeviceIds ids = {};
            if (ask(KMT_DEVICE_IDS, &ids, sizeof ids)) {
                x.vendor = ids.vendor;
                x.device = ids.device;
            }
            LARGE_INTEGER umd = {};
            if (ask(KMT_UMD_VERSION, &umd, sizeof umd) && umd.QuadPart)
                x.driver = format("%u.%u.%u.%u", HIWORD(umd.HighPart), LOWORD(umd.HighPart), HIWORD(umd.LowPart), LOWORD(umd.LowPart));
            KmtSegmentSize segments = {};
            if (ask(KMT_SEGMENT_SIZE, &segments, sizeof segments)) x.memory = segments.video;
            x.screens = static_cast<int>(list[i].sources);
            out.push_back(x);
        }
        close(&list[i].adapter);
    }
    if (left_out) *left_out = skipped;
    return out;
}
// The version resource's product version of a loaded module (dgVoodoo 2.87.5 is 2.8.7.5; its file version is
// DirectX's 4.7.1.3000), "" without one.
std::string module_version(HMODULE module) {
    HRSRC info = module ? FindResourceW(module, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(16)) : nullptr;   // RT_VERSION
    HGLOBAL data = info ? LoadResource(module, info) : nullptr;
    const auto* bytes = data ? static_cast<const uint8_t*>(LockResource(data)) : nullptr;
    const DWORD size = info ? SizeofResource(module, info) : 0;
    for (DWORD i = 0; bytes && i + 52 <= size; i += 4) {
        DWORD signature;
        std::memcpy(&signature, bytes + i, 4);
        if (signature != 0xFEEF04BD) continue;
        DWORD ms, ls;
        std::memcpy(&ms, bytes + i + 16, 4);
        std::memcpy(&ls, bytes + i + 20, 4);
        return format("%u.%u.%u.%u", HIWORD(ms), LOWORD(ms), HIWORD(ls), LOWORD(ls));
    }
    return {};
}

// The values of a dgVoodoo.conf that bear on how the game is drawn.
std::string dgvoodoo_settings(const std::string& file) {
    static const char* const KEYS[] = {"OutputAPI", "Adapters", "FullScreenMode", "ScalingMode", "Resampling",
                                       "PresentationModel", "FullscreenAttributes", "FPSLimit", "VideoCard", "VRAM",
                                       "Filtering", "Antialiasing", "AppControlledScreenMode", "ForceVerticalSync",
                                       "FastVideoMemoryAccess", "DepthBuffersBitDepth", "Default3DRenderFormat",
                                       "SuppressAMDBlacklist"};
    const std::string text = read_file(file, 1 << 20);
    if (text.empty()) return "no dgVoodoo.conf";
    std::string section, out;
    bool directx = false;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find_first_of("\r\n", at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = text.find_first_not_of("\r\n", end);
        if (at == std::string::npos) at = text.size();
        if (line.empty() || line[0] == ';') continue;
        if (line[0] == '[') {
            section = line;
            directx = section.compare(0, 8, "[DirectX") == 0 || section == "[General]" || section == "[GeneralExt]";
            continue;
        }
        const size_t eq = line.find('=');
        if (!directx || eq == std::string::npos) continue;
        std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        key.erase(key.find_last_not_of(" \t") + 1);
        const size_t v = value.find_first_not_of(" \t");
        value = v == std::string::npos ? std::string() : value.substr(v);
        value.erase(value.find_last_not_of(" \t") + 1);
        for (const char* k : KEYS)
            if (key == k) out += (out.empty() ? "" : ", ") + key + " " + (value.empty() ? std::string("(empty)") : value);
    }
    return out;
}

const char* scale_name(const std::string& v) {
    return v == "2" ? "twice" : v == "3" ? "three times" : v == "1" ? "normal" : v.empty() ? "normal (not chosen)" : "?";
}

std::string g_card;   // the display adapters' names and drivers, for the issue page

std::vector<std::string> summary_lines(bool at_report) {
    std::vector<std::string> lines;
    lines.push_back(format("OpenLocoland: %s", LOCOFIX_VERSION));
    std::string edition, code;
    read_edition(edition, code);
    lines.push_back("game: " + (edition.empty() ? std::string("not recorded (no logs\\edition.txt: a build older than v0.2.14, "
                                                              "or one made by hand)")
                                                : edition));
    // Windows
    using RtlGetVersion_t = LONG(WINAPI*)(OSVERSIONINFOW*);
    auto rtl = reinterpret_cast<RtlGetVersion_t>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    OSVERSIONINFOW os = {sizeof os};
    if (rtl) rtl(&os);
    DWORD ubr = 0;
    reg_dword(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "UBR", ubr);
    const std::string display = reg_text(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "DisplayVersion");
    BOOL wow = FALSE;
    IsWow64Process(GetCurrentProcess(), &wow);
    const char* name = os.dwMajorVersion == 10 ? (os.dwBuildNumber >= 22000 ? "Windows 11" : "Windows 10")
                       : os.dwMajorVersion == 6 && os.dwMinorVersion == 3 ? "Windows 8.1"
                       : os.dwMajorVersion == 6 && os.dwMinorVersion == 2 ? "Windows 8"
                       : os.dwMajorVersion == 6 && os.dwMinorVersion == 1 ? "Windows 7" : "Windows";
    lines.push_back(format("Windows: %s%s%s, %lu.%lu.%lu.%lu, %s", name, display.empty() ? "" : " ", display.c_str(),
                           os.dwMajorVersion, os.dwMinorVersion, os.dwBuildNumber, ubr, wow ? "64-bit" : "32-bit"));
    // processor and memory
    std::string cpu = reg_text(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString");
    SYSTEM_INFO si = {};
    GetNativeSystemInfo(&si);
    lines.push_back(format("processor: %s, %lu logical", cpu.empty() ? "?" : cpu.c_str(), si.dwNumberOfProcessors));
    MEMORYSTATUSEX memory = {sizeof memory};
    GlobalMemoryStatusEx(&memory);
    lines.push_back(format("memory: %.1f GB, %.1f GB free", memory.ullTotalPhys / 1073741824.0, memory.ullAvailPhys / 1073741824.0));
    // display adapters
    int left_out = 0;
    const std::vector<Adapter> list = adapters(&left_out);
    if (list.empty()) lines.push_back("display adapters: none listed");
    for (size_t i = 0; i < list.size(); ++i) {
        const Adapter& a = list[i];
        lines.push_back(format("display adapter %u: %s - vendor %s (%04X), device %04X, driver %s, video memory %llu MB, %d output%s",
                               static_cast<unsigned>(i + 1), a.name.c_str(), vendor_name(a.vendor), a.vendor, a.device,
                               a.driver.empty() ? "?" : a.driver.c_str(), a.memory >> 20, a.screens, a.screens == 1 ? "" : "s"));
    }
    if (left_out) lines.push_back(format("display adapters left out: %d (software, or not for drawing)", left_out));
    g_card.clear();   // every one: the first listed is not always the one the game draws with
    for (const Adapter& a : list) g_card += (g_card.empty() ? "" : "; ") + a.name + (a.driver.empty() ? "" : " (driver " + a.driver + ")");
    // the drawing layers (draw_gateway.cpp): the DDRAW.dll the exe's import loaded (Windows' own, unless a DLL lies
    // beside the exe), the folders of draw\ (a dgVoodoo2's settings), the launcher's choice; which layer drew is the
    // "drawing layer:" line, which Direct3D the "graphics: drawn through" line once a level loads
    char path[MAX_PATH] = "";
    HMODULE ddraw = GetModuleHandleA("ddraw.dll");
    if (ddraw) GetModuleFileNameA(ddraw, path, MAX_PATH);
    const bool beside = ddraw && _strnicmp(path, patch::game_folder().c_str(), patch::game_folder().size()) == 0 &&
                        !std::strchr(path + patch::game_folder().size(), '\\');
    const std::string version = module_version(ddraw);
    if (!ddraw) lines.push_back("the exe's DDRAW.dll: not loaded");
    else lines.push_back(format("the exe's DDRAW.dll: %s%s, product version %s", beside ? "beside the exe - " : "", patch::mask_user(path).c_str(),
                                version.empty() ? "?" : version.c_str()));
    if (beside) lines.push_back("dgVoodoo.conf beside the exe: " + dgvoodoo_settings(patch::game_folder() + "dgVoodoo.conf"));
    std::string folders;
    WIN32_FIND_DATAA found;
    HANDLE find = FindFirstFileA((patch::game_folder() + "draw\\*").c_str(), &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || found.cFileName[0] == '.') continue;
            folders += (folders.empty() ? "" : ", ") + std::string(found.cFileName);
            const std::string conf = patch::game_folder() + "draw\\" + found.cFileName + "\\dgVoodoo.conf";
            if (GetFileAttributesA(conf.c_str()) != INVALID_FILE_ATTRIBUTES)
                lines.push_back(format("draw\\%s\\dgVoodoo.conf: %s", found.cFileName, dgvoodoo_settings(conf).c_str()));
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    lines.push_back("drawing layers in draw\\: " + (folders.empty() ? std::string("none") : folders));
    const std::string chosen = reg_text(HKEY_CURRENT_USER, REG_KEY, "DrawLayer");
    DWORD api = 0;
    reg_dword(HKEY_CURRENT_USER, REG_KEY, "GraphicsApi", api);
    lines.push_back(format("graphics (the launcher's choice): %s - which layer drew is the \"drawing layer:\" line",
                           !chosen.empty() ? chosen.c_str()
                           : api == 1 || api == 2 ? (api == 1 ? "not saved yet; the old choice dgVoodoo2 DirectX 11" : "not saved yet; the old choice dgVoodoo2 DirectX 12")
                                                  : "not saved yet (LocoFixDraw)"));
    // the screen
    DEVMODEW mode = {};
    mode.dmSize = sizeof mode;
    EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode);
    using GetThreadContext_t = HANDLE(WINAPI*)();
    using Awareness_t = int(WINAPI*)(HANDLE);
    using SystemDpi_t = UINT(WINAPI*)();
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    auto get_context = reinterpret_cast<GetThreadContext_t>(GetProcAddress(user32, "GetThreadDpiAwarenessContext"));
    auto awareness = reinterpret_cast<Awareness_t>(GetProcAddress(user32, "GetAwarenessFromDpiAwarenessContext"));
    auto system_dpi = reinterpret_cast<SystemDpi_t>(GetProcAddress(user32, "GetDpiForSystem"));
    int scale = 0;
    if (get_context && awareness && system_dpi && awareness(get_context()) != 0) {
        scale = static_cast<int>(system_dpi() * 100 / 96);   // the thread sees real pixels: Windows' own figure
    } else if (GetSystemMetrics(SM_CXSCREEN) > 0) {
        // unaware (the start, and the launcher's thread): Windows scales the screen it shows us by its scale
        scale = static_cast<int>((mode.dmPelsWidth * 100 + GetSystemMetrics(SM_CXSCREEN) / 2) / GetSystemMetrics(SM_CXSCREEN));
    }
    lines.push_back(format("screen: primary monitor %lux%lu at %lu Hz, Windows scale %d %%, %d monitor%s", mode.dmPelsWidth,
                           mode.dmPelsHeight, mode.dmDisplayFrequency, scale, GetSystemMetrics(SM_CMONITORS),
                           GetSystemMetrics(SM_CMONITORS) == 1 ? "" : "s"));
    // the game's settings
    DWORD w = 0, h = 0, bpp = 0, full = 0;
    if (reg_dword(HKEY_CURRENT_USER, REG_KEY, "ScreenX", w) && reg_dword(HKEY_CURRENT_USER, REG_KEY, "ScreenY", h)) {
        reg_dword(HKEY_CURRENT_USER, REG_KEY, "BPP", bpp);
        reg_dword(HKEY_CURRENT_USER, REG_KEY, "FullScreen", full);
        lines.push_back(format("game mode (%s): %lux%lu, %s, %lu bit", at_report ? "saved" : "the last start's choice", w, h,
                               full ? "full screen" : "window", bpp));
    } else {
        lines.push_back("game mode: not chosen yet (no ScreenX / ScreenY)");
    }
    lines.push_back(format("interface: %s, editor's %s, minimap %s", scale_name(reg_text(HKEY_CURRENT_USER, REG_PLAYERS, "InterfaceScale")),
                           scale_name(reg_text(HKEY_CURRENT_USER, REG_PLAYERS, "EditorInterfaceScale")),
                           scale_name(reg_text(HKEY_CURRENT_USER, REG_PLAYERS, "MinimapSize"))));
    const std::string language = at_report ? language_code() : reg_text(HKEY_CURRENT_USER, REG_KEY, "Language");
    lines.push_back("language: " + (language.empty() ? std::string("not chosen yet (the system's, else English)") : language));
    return lines;
}

// ---- the zip ----

uint32_t crc32(const std::string& data) {
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    uint32_t c = 0xFFFFFFFFu;
    for (unsigned char b : data) c = table[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

void put16(std::string& s, unsigned v) {
    s += static_cast<char>(v & 0xFF);
    s += static_cast<char>((v >> 8) & 0xFF);
}
void put32(std::string& s, uint32_t v) {
    put16(s, v & 0xFFFF);
    put16(s, v >> 16);
}

// The files, stored (no compression): logs are small, and any unzip tool reads it.
std::string make_zip(const std::vector<std::pair<std::string, std::string>>& files) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    const unsigned time = (t.wHour << 11) | (t.wMinute << 5) | (t.wSecond / 2);
    const unsigned date = ((t.wYear - 1980) << 9) | (t.wMonth << 5) | t.wDay;
    std::string zip, central;
    for (const auto& f : files) {
        const uint32_t crc = crc32(f.second), size = static_cast<uint32_t>(f.second.size()), offset = static_cast<uint32_t>(zip.size());
        std::string header;
        put16(header, 20);   // version needed
        put16(header, 0);    // flags
        put16(header, 0);    // stored
        put16(header, time);
        put16(header, date);
        put32(header, crc);
        put32(header, size);
        put32(header, size);
        put16(header, static_cast<unsigned>(f.first.size()));
        put16(header, 0);    // no extra field
        put32(zip, 0x04034b50);
        zip += header + f.first + f.second;
        put32(central, 0x02014b50);
        put16(central, 20);   // made by
        central += header;
        put16(central, 0);    // comment
        put16(central, 0);    // disk
        put16(central, 1);    // a text file
        put32(central, 0);
        put32(central, offset);
        central += f.first;
    }
    const uint32_t at = static_cast<uint32_t>(zip.size());
    zip += central;
    put32(zip, 0x06054b50);
    put16(zip, 0);
    put16(zip, 0);
    put16(zip, static_cast<unsigned>(files.size()));
    put16(zip, static_cast<unsigned>(files.size()));
    put32(zip, static_cast<uint32_t>(central.size()));
    put32(zip, at);
    put16(zip, 0);
    return zip;
}

// The dated error logs newer than error.log, newest first, at most three: this run's (the game renames it to
// error.log only when it ends) and those of runs that crashed or were killed.
std::vector<std::string> dated_error_logs() {
    const std::string folder = patch::log_folder();
    WIN32_FILE_ATTRIBUTE_DATA error = {};
    const bool has_error = GetFileAttributesExA((folder + "error.log").c_str(), GetFileExInfoStandard, &error) != 0;
    std::vector<std::pair<std::string, FILETIME>> found_logs;
    WIN32_FIND_DATAA found;
    HANDLE h = FindFirstFileA((folder + "error????-??-?? ??h??m??.log").c_str(), &found);
    if (h != INVALID_HANDLE_VALUE) {
        do
            if (!has_error || CompareFileTime(&found.ftLastWriteTime, &error.ftLastWriteTime) > 0)
                found_logs.emplace_back(found.cFileName, found.ftLastWriteTime);
        while (FindNextFileA(h, &found));
        FindClose(h);
    }
    std::sort(found_logs.begin(), found_logs.end(),
              [](const auto& a, const auto& b) { return CompareFileTime(&a.second, &b.second) > 0; });
    std::vector<std::string> out;
    for (size_t i = 0; i < found_logs.size() && i < 3; ++i) out.push_back(found_logs[i].first);
    return out;
}
std::string url_encode(const std::string& utf8) {
    std::string out;
    for (unsigned char c : utf8) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<char>(c);
        else out += format("%%%02X", c);
    }
    return out;
}

// The text of the GitHub issue: what to write, and the facts that are no one's personal data. `desync`: a network
// match's desync (mp.cpp's facts: the side, the map, the turn and step, the two hashes) - the issue asks for both
// players' zips.
std::wstring issue_url(const std::string& zip_name, const std::string& desync = {}, bool refusal = false) {
    std::string edition, code;
    read_edition(edition, code);
    using RtlGetVersion_t = LONG(WINAPI*)(OSVERSIONINFOW*);
    auto rtl = reinterpret_cast<RtlGetVersion_t>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    OSVERSIONINFOW os = {sizeof os};
    if (rtl) rtl(&os);
    DWORD api = 0;
    reg_dword(HKEY_CURRENT_USER, REG_KEY, "GraphicsApi", api);
    const std::string ask =
        refusal
            ? format("**Multiplayer: the two games are not the same** - the match was refused.\n\n"
                     "**Did either player change, copy or add anything in the game's folder** (a mod, a map, scripts)?\n\n\n"
                     "Please attach the zips of BOTH players to this one issue - each makes one with MAKE A PROBLEM REPORT "
                     "on the MULTIPLAYER page (OpenLocoland-mp-report-...). This one: %s\n\n",
                     zip_name.c_str())
        : desync.empty()
            ? format("**What happened** (and what you expected instead):\n\n\n"
                     "**How to make it happen again** (the mission or map, the steps):\n\n\n"
                     "Please attach the zip from your desktop: %s\n\n",
                     zip_name.c_str())
            : format("**Multiplayer desync**: the match ended because the two games stopped agreeing.\n\n"
                     "**What the players did just before** (if you remember):\n\n\n"
                     "Please attach the zips of BOTH players to this one issue - each player has one on the desktop "
                     "(OpenLocoland-desync-host-... and OpenLocoland-desync-join-...). This one: %s\n\n",
                     zip_name.c_str());
    const std::string body = ask + format(
        "---\n%sOpenLocoland: %s\nGame: %s\nWindows: %lu.%lu.%lu\nGraphics cards: %s\nGraphics: %s\n",
        desync.c_str(), LOCOFIX_VERSION, code.empty() ? "not recorded" : code.c_str(), os.dwMajorVersion, os.dwMinorVersion,
        os.dwBuildNumber, g_card.empty() ? "?" : g_card.c_str(), api == 1 ? "DirectX 11" : api == 2 ? "DirectX 12" : api == 3 ? "LocoFixDraw (test)" : "Automatic");
    const char* title = refusal ? "Multiplayer%3A%20the%20games%20are%20not%20the%20same" : desync.empty() ? "" : "Multiplayer%20desync";
    const std::string url = std::string("?title=") + title + "&body=" + url_encode(body);
    std::wstring w = NEW_ISSUE_URL;
    for (char c : url) w += static_cast<wchar_t>(static_cast<unsigned char>(c));
    return w;
}

// A launcher text with its \n written as new lines (language.ini keeps a value on one line).
std::wstring text_of(const char* key, const wchar_t* fallback) {
    std::wstring t = launcher_text(key, fallback);
    for (size_t at; (at = t.find(L"\\n")) != std::wstring::npos;) t.replace(at, 2, L"\n");
    return t;
}

std::wstring desktop_folder() {
    PWSTR path = nullptr;
    std::wstring folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &path))) folder = path;
    CoTaskMemFree(path);
    return folder;
}

void show_in_folder(const std::wstring& file) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool shown = false;
    if (PIDLIST_ABSOLUTE item = ILCreateFromPathW(file.c_str())) {
        shown = SUCCEEDED(SHOpenFolderAndSelectItems(item, 0, nullptr, 0));
        ILFree(item);
    }
    if (SUCCEEDED(com)) CoUninitialize();
    patch::log("report: the folder %s", shown ? "opened with the zip selected" : "could not be opened");
}

// The network lines of a log (lan.cpp's "lan:", mp.cpp's "mp:", restart.cpp's "restart:") with every IPv4 address
// written <address>: a match over the internet would put the other player's address in a public report. `all`:
// every line (the match's own logs, mp.txt and its earlier ones, which are network lines throughout).
std::string mask_addresses(const std::string& text, bool all = false) {
    std::string out;
    out.reserve(text.size());
    for (size_t start = 0; start < text.size();) {
        size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end + 1;
        const std::string line = text.substr(start, end - start);
        start = end;
        if (!all && line.find("lan: ") == std::string::npos && line.find("mp: ") == std::string::npos &&
            line.find("restart: ") == std::string::npos) {
            out += line;
            continue;
        }
        for (size_t i = 0; i < line.size();) {
            const bool begins = std::isdigit(static_cast<unsigned char>(line[i])) &&
                                (i == 0 || !(std::isalnum(static_cast<unsigned char>(line[i - 1])) || line[i - 1] == '.'));
            size_t j = i;
            int parts = 0;
            while (begins && parts < 4) {   // n.n.n.n, each 1-3 digits
                size_t k = j;
                while (k < line.size() && k - j < 4 && std::isdigit(static_cast<unsigned char>(line[k]))) ++k;
                if (k == j || k - j > 3) break;
                ++parts;
                j = k;
                if (parts < 4) {
                    if (j < line.size() && line[j] == '.') ++j;
                    else break;
                }
            }
            if (parts == 4 && (j == line.size() || !(std::isalnum(static_cast<unsigned char>(line[j])) || line[j] == '.'))) {
                out += "<address>";
                i = j;
            } else {
                out += line[i++];
            }
        }
    }
    // a host given by its name (JOIN GAME takes a name as well as an address): the word after these, up to the port
    for (const char* mark : {"--mp-join ", "--mp-relay-host ", "--mp-relay-join ", "lan: joining ", "lan: joined "}) {
        for (size_t at = out.find(mark); at != std::string::npos; at = out.find(mark, at + 1)) {
            const size_t from = at + std::strlen(mark);
            size_t to = from;
            while (to < out.size() && out[to] != ':' && out[to] != ' ' && out[to] != '\r' && out[to] != '\n') ++to;
            if (to > from && out.compare(from, to - from, "<address>") != 0) out.replace(from, to - from, "<address>");
        }
    }
    return out;
}

// mp.txt for a report: no chat line's text. The game writes only "CHAT mine" / "CHAT theirs" there (mp.cpp chat_add);
// an mp.txt left by an older build has the text after it, which is cut here (the game's own system lines stay).
// The zip is attached to a public issue.
std::string without_chat(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t start = 0; start < text.size();) {
        size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end + 1;
        std::string line = text.substr(start, end - start);
        start = end;
        for (const char* kind : {"CHAT mine ", "CHAT theirs "}) {
            const size_t n = std::strlen(kind);
            if (line.compare(0, n, kind) != 0) continue;
            line = std::string(kind, n - 1) + "\n";
        }
        out += line;
    }
    return out;
}

// The files of a report: the summary, the logs (and `more` of the logs folder), the user's folder and the network
// addresses masked.
std::vector<std::pair<std::string, std::string>> report_files(const std::vector<std::string>& more = {}) {
    const std::string logs = patch::log_folder();
    std::vector<std::pair<std::string, std::string>> files;
    // the summary as it is now (the launcher's choices so far saved), and the previous run's Direct3D
    std::string summary = "OpenLocoland problem report - nothing personal: the user's folder is written <user>\r\n";
    for (const std::string& line : summary_lines(true)) summary += line + "\r\n";
    const std::string previous = read_file(logs + "LocoFix-previous.log");
    const size_t drawn = previous.find("\ngraphics: drawn through ");   // options.cpp's line, not the summary's mention
    summary += drawn != std::string::npos
                   ? "previous run: " + previous.substr(drawn + 1, previous.find_first_of("\r\n", drawn + 1) - drawn - 1) + "\r\n"
                   : std::string("previous run: no level loaded (which Direct3D drew is not known)\r\n");
    files.emplace_back("summary.txt", patch::mask_user(summary));
    std::vector<std::string> names = {"LocoFix.log", "LocoFix-previous.log", "LocoFix-crash.log", "error.log"};
    for (int n = 2; n <= patch::MAX_COPIES; ++n) names.push_back("LocoFix-" + std::to_string(n) + ".log");   // a second game's (locofix.cpp)
    for (const std::string& dated : dated_error_logs()) names.push_back(dated);
    for (const char* n : {"install.log", "edition.txt", "edition-report.tsv", "mods.txt", "maps-moved.txt"}) names.push_back(n);   // mods.txt: mods.cpp
    // the network matches: the last three matches' logs (mp.cpp keeps mp-1.txt and mp-2.txt), the refusals of files
    // with both sides' lists (mp_files.cpp), never the players' chat or an address
    for (const char* n : {"mp.txt", "mp-1.txt", "mp-2.txt", "mp-refusals.txt"}) names.push_back(n);
    for (const std::string& m : more)
        if (std::find(names.begin(), names.end(), m) == names.end()) names.push_back(m);
    for (const std::string& name : names) {
        if (GetFileAttributesA((logs + name).c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        bool cut = false;
        std::string text = read_file(logs + name, MAX_FILE_BYTES, &cut);
        if (cut) text = "[... the beginning left out: the last 4 MB of the file follow ...]\r\n" + text;
        const bool match_log = name == "mp.txt" || name == "mp-1.txt" || name == "mp-2.txt";
        if (match_log) text = without_chat(text);
        files.emplace_back(name, mask_addresses(patch::mask_user(text), match_log));
    }
    // what a network match compares, as this copy has it (mp_files.cpp): the scripts, the mods, the maps, the build's
    // own list against the files
    files.emplace_back("multiplayer.txt", mask_addresses(patch::mask_user(mp_files_report())));
    return files;
}

// files as <prefix>-<date>.zip on the desktop; its path (empty with error set when it could not be written).
std::wstring write_zip(const std::vector<std::pair<std::string, std::string>>& files, const char* prefix, std::string& zip_name,
                       DWORD& error) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    zip_name = format("%s-%04u-%02u-%02u-%02u%02u%02u.zip", prefix, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    const std::wstring folder = desktop_folder();
    const std::wstring path = folder + L"\\" + std::wstring(zip_name.begin(), zip_name.end());
    const std::string zip = make_zip(files);
    HANDLE f = folder.empty() ? INVALID_HANDLE_VALUE
                              : CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD written = 0;
    const bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, zip.data(), static_cast<DWORD>(zip.size()), &written, nullptr) &&
                    written == zip.size();
    error = ok ? 0 : GetLastError();
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    std::string list;
    for (const auto& file : files) list += (list.empty() ? "" : ", ") + file.first;
    if (!ok) {
        if (f != INVALID_HANDLE_VALUE) DeleteFileW(path.c_str());
        patch::log("report: %ls could not be written (error %lu)", path.c_str(), error);
        return L"";
    }
    patch::log("report: %ls written, %u bytes: %s", path.c_str(), static_cast<unsigned>(zip.size()), list.c_str());
    return path;
}

// report_question with the zip's name in it.
std::wstring report_question_text(const std::string& zip_name) {
    std::wstring question = text_of(
        "report_question",
        L"The report is on your desktop: %1\n\nOpen GitHub's page for a new problem report in your browser? You attach the zip "
        L"there yourself - nothing is sent by itself.");
    const size_t mark = question.find(L"%1");
    if (mark != std::wstring::npos) question.replace(mark, 2, std::wstring(zip_name.begin(), zip_name.end()));
    return question;
}

// After the player's answer: the zip's folder, and GitHub's page when the answer was yes.
void answered(HWND owner, bool open, const std::wstring& path, const std::wstring& url) {
    show_in_folder(path);
    if (!open) {
        patch::log("report: GitHub's page not opened (the player's answer)");
        return;
    }
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const INT_PTR opened = reinterpret_cast<INT_PTR>(ShellExecuteW(owner, L"open", url.c_str(), nullptr, nullptr,
                                                                   SW_SHOWNORMAL));
    if (SUCCEEDED(com)) CoUninitialize();
    patch::log("report: GitHub's new issue page %s", opened > 32 ? "opened in the browser" : "did not open");
}

// The report: the zip on the desktop, the question about GitHub's page, the zip's folder opened.
void make_report(HWND dialog) {
    std::string zip_name;
    DWORD error = 0;
    const std::wstring path = write_zip(report_files(), "OpenLocoland-report", zip_name, error);
    if (path.empty()) {
        const std::wstring text = text_of("report_failed", L"The report could not be written to the desktop (error %1).");
        std::wstring shown = text;
        const size_t mark = shown.find(L"%1");
        if (mark != std::wstring::npos) shown.replace(mark, 2, std::to_wstring(error));
        MessageBoxW(dialog, shown.c_str(), L"OpenLocoland", MB_OK | MB_ICONWARNING);
        return;
    }
    // the question first, then the folder: an Explorer window opened before it covered the question
    const std::wstring question = report_question_text(zip_name);
    const std::wstring url = issue_url(zip_name);   // no name, no path: it can be in the log
    patch::log("report: GitHub's page asked about: %ls", url.c_str());
    const bool open = MessageBoxW(dialog, question.c_str(), L"OpenLocoland",
                                  MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_SETFOREGROUND) == IDYES;
    answered(dialog, open, path, url);
}

// ---- the launcher ----

using DialogBoxParamA_t = INT_PTR(WINAPI*)(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM);
DialogBoxParamA_t g_dialog_box = nullptr;
DLGPROC g_launcher_proc = nullptr;
HFONT g_font = nullptr;
bool g_offered = false;   // the question after a crash, once a run

int text_width(HWND control, const std::wstring& text) {
    const HDC dc = GetDC(control);
    const HGDIOBJ old = SelectObject(dc, reinterpret_cast<HGDIOBJ>(SendMessageW(control, WM_GETFONT, 0, 0)));
    SIZE size = {};
    GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &size);
    SelectObject(dc, old);
    ReleaseDC(control, dc);
    return size.cx;
}

RECT dialog_rect(HWND dialog, int x, int y, int w, int h) {
    RECT r = {x, y, x + w, y + h};
    MapDialogRect(dialog, &r);
    return r;
}

// The buttons' labels in the chosen language (their places are add_button's).
void relabel(HWND dialog) {
    if (HWND button = GetDlgItem(dialog, ID_REPORT)) SetWindowTextW(button, launcher_text("report_problem", L"Report a problem").c_str());
    if (HWND folder = GetDlgItem(dialog, ID_FOLDER)) SetWindowTextW(folder, launcher_text("open_folder", L"Game folder").c_str());
}

// The game's folder (the exe's) in Explorer - its maps, mods and music (a player's idea on the project's Discord,
// 2026-11-30). Under Wine, Wine's own explorer opens it.
void open_game_folder(HWND dialog) {
    wchar_t exe[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring folder(exe, n);
    const size_t slash = folder.find_last_of(L"\\/");
    if (slash != std::wstring::npos) folder.resize(slash);
    const INT_PTR r = reinterpret_cast<INT_PTR>(ShellExecuteW(dialog, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    patch::log("report: the game's folder opened - %s", r > 32 ? "yes" : "failed");
}

// A row of their own above OK and Cancel, once every module has moved those to their place: the dialog grows by
// one row, OK and Cancel go down by it, and Report a problem and Game folder share their old line, half each, from
// the dialog's left margin to Cancel's right edge (the launcher is narrow: beside OK there was no room for two).
// launcher_layout.cpp then widens the window and puts all four in one row.
void add_button(HWND dialog) {
    HWND ok = GetDlgItem(dialog, IDOK), cancel = GetDlgItem(dialog, IDCANCEL);
    if (!ok || GetDlgItem(dialog, ID_REPORT)) return;
    RECT o, c;
    GetWindowRect(ok, &o);
    MapWindowPoints(nullptr, dialog, reinterpret_cast<POINT*>(&o), 2);
    c = o;
    if (cancel) {
        GetWindowRect(cancel, &c);
        MapWindowPoints(nullptr, dialog, reinterpret_cast<POINT*>(&c), 2);
    }
    const RECT left = dialog_rect(dialog, 7, 0, 0, 0), gap = dialog_rect(dialog, 0, 0, 4, 4);
    const int h = o.bottom - o.top, step = h + gap.bottom;
    // the dialog one row taller, OK and Cancel one row lower
    RECT d;
    GetWindowRect(dialog, &d);
    SetWindowPos(dialog, nullptr, 0, 0, d.right - d.left, d.bottom - d.top + step, SWP_NOMOVE | SWP_NOZORDER);
    SetWindowPos(ok, nullptr, o.left, o.top + step, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    if (cancel) SetWindowPos(cancel, nullptr, c.left, c.top + step, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    LOGFONTW font = {};
    GetObjectW(reinterpret_cast<HGDIOBJ>(SendMessageW(dialog, WM_GETFONT, 0, 0)), sizeof font, &font);
    lstrcpyW(font.lfFaceName, L"Microsoft Sans Serif");   // as update_check.cpp: the TrueType face has every pack's letters
    g_font = CreateFontIndirectW(&font);
    const int whole = max(c.right, o.right) - left.left, half = (whole - gap.right) / 2;
    auto make = [&](int id, int x, int w) {
        HWND b = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, x, o.top, w, h, dialog,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog, GWLP_HINSTANCE)), nullptr);
        SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), FALSE);
        return b;
    };
    HWND button = make(ID_REPORT, left.left, half);
    HWND folder = make(ID_FOLDER, left.left + whole - half, half);
    // in the tab order before OK: Report a problem, then Game folder
    SetWindowPos(button, GetWindow(ok, GW_HWNDPREV), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    SetWindowPos(folder, button, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    relabel(dialog);
}

void offer_after_crash(HWND dialog) {
    if (g_offered || !crashed_last_run()) return;
    g_offered = true;
    const std::wstring text = text_of("report_after_crash",
                                            L"The game ended with an error the last time. Make a problem report now? It is a "
                                            L"zip of the logs on your desktop; nothing is sent by itself.");
    const int answer = MessageBoxW(dialog, text.c_str(), L"OpenLocoland", MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND);
    patch::log("report: offered after the last run's crash - %s", answer == IDYES ? "yes" : "no");
    if (answer == IDYES) make_report(dialog);
}

INT_PTR CALLBACK launcher_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && LOWORD(w) == ID_REPORT && HIWORD(w) == BN_CLICKED) {
        patch::log("report: the button");
        make_report(dialog);
        return TRUE;
    }
    if (m == WM_COMMAND && LOWORD(w) == ID_FOLDER && HIWORD(w) == BN_CLICKED) {
        open_game_folder(dialog);
        return TRUE;
    }
    if (m == WM_REPORT_PLACE) {
        add_button(dialog);
        // the dialog shows itself when its queue is first empty, after this message: the question waits for it
        if (crashed_last_run() && !g_offered) SetTimer(dialog, TIMER_OFFER, 400, nullptr);
        return TRUE;
    }
    if (m == WM_TIMER && w == TIMER_OFFER) {
        KillTimer(dialog, TIMER_OFFER);
        offer_after_crash(dialog);
        return TRUE;
    }
    const INT_PTR result = g_launcher_proc(dialog, m, w, l);
    if (m == WM_INITDIALOG) PostMessageW(dialog, WM_REPORT_PLACE, 0, 0);
    if (m == WM_DESTROY && g_font) {
        DeleteObject(g_font);
        g_font = nullptr;
    }
    return result;
}

INT_PTR WINAPI DialogBoxParamA_report(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM param) {
    if (!IS_INTRESOURCE(name) && lstrcmpiA(name, "START_DIALOG") == 0) {
        g_launcher_proc = proc;
        proc = &launcher_proc;
    }
    return g_dialog_box(instance, name, parent, proc, param);
}

using LogWrite_t = void(__cdecl*)(void* log, const char* format, ...);
LogWrite_t g_log_write = nullptr;   // the engine's Log_Write, through its trampoline

// error.log's lines with the user's folder masked: formatted here, written by the engine's own code.
void __cdecl log_write(void* log, const char* format, ...) {
    if (!format) return;
    char line[4096];
    va_list a;
    va_start(a, format);
    const int n = std::vsnprintf(line, sizeof line, format, a);
    va_end(a);
    if (n < 0) return;
    std::string text = patch::mask_user(line);
    if (text.size() > 1000) text.resize(1000);   // the engine's buffer is 1024 bytes
    g_log_write(log, "%s", text.c_str());
}
}  // namespace

// mp.cpp, after a desync: the report as OpenLocoland-desync-<host|join>-<date>.zip on the desktop - the problem report's
// files with the match's mp.txt (the players' chat written out) and mp_det.txt (the hash of every step, the state of
// the step after the desync); the side in the name tells the two players' reports apart in one issue. Then what the
// launcher's "Report a problem" does: `ended` (the match ended, in the player's language) and report_question - GitHub's
// page for a new issue, its text filled in with `facts` and a request for both players' zips; the player attaches the
// zip there, nothing is sent by itself - and the zip's folder. `ask` false (LOCOFIX_MP_NOBOX=1, the tests): no question,
// the page's address only in LocoFix.log.
void desync_report(bool hosting, const std::string& facts, const std::wstring& ended, bool ask) {
    std::string zip_name;
    DWORD error = 0;
    auto files = report_files({"mp.txt", "mp_det.txt"});
    for (auto& file : files)
        if (file.first == "mp.txt") file.second = without_chat(file.second);
    const std::wstring path =
        write_zip(files, hosting ? "OpenLocoland-desync-host" : "OpenLocoland-desync-join", zip_name, error);
    std::wstring text = ended + L"\n\n";
    if (path.empty()) {
        std::wstring failed = text_of("report_failed", L"The report could not be written to the desktop (error %1).");
        const size_t mark = failed.find(L"%1");
        if (mark != std::wstring::npos) failed.replace(mark, 2, std::to_wstring(error));
        if (ask) MessageBoxW(nullptr, (text + failed).c_str(), L"OpenLocoland", MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
        return;
    }
    text += report_question_text(zip_name);
    const std::wstring url = issue_url(zip_name, patch::mask_user(facts));   // no name, no path: it can be in the log
    patch::log("report: GitHub's page asked about: %ls", url.c_str());
    if (!ask) {
        patch::log("report: no question (LOCOFIX_MP_NOBOX=1) - GitHub's page not opened");
        return;
    }
    const bool open = MessageBoxW(nullptr, text.c_str(), L"OpenLocoland",
                                  MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 | MB_TOPMOST | MB_SETFOREGROUND) == IDYES;
    answered(nullptr, open, path, url);
}

// The MULTIPLAYER page's MAKE A PROBLEM REPORT, after a refusal of files (lan.cpp LanReport): the problem report as
// OpenLocoland-mp-report-<date>.zip on the desktop (report_files: the matches' logs, the refusals with both sides'
// lists, multiplayer.txt), the question about GitHub's page - its text the last refusal's detail, in English, and a
// request for both players' zips - and the zip's folder. Nothing is sent by itself.
void mp_problem_report() {
    std::string zip_name;
    DWORD error = 0;
    HWND owner = GetActiveWindow();
    const std::wstring path = write_zip(report_files(), "OpenLocoland-mp-report", zip_name, error);
    if (path.empty()) {
        std::wstring failed = text_of("report_failed", L"The report could not be written to the desktop (error %1).");
        const size_t mark = failed.find(L"%1");
        if (mark != std::wstring::npos) failed.replace(mark, 2, std::to_wstring(error));
        MessageBoxW(owner, failed.c_str(), L"OpenLocoland", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
        return;
    }
    // the last refusal of logs\mp-refusals.txt (mp_files.cpp): game files, editions, languages - no address, no name of a
    // person; only its ASCII lines' text (the page's words are in the pack's code page)
    std::string refusals = read_file(patch::log_folder() + "mp-refusals.txt", 1u << 20);
    const size_t last = refusals.rfind("==== ");
    std::string facts = last == std::string::npos ? std::string("No refusal recorded.\n") : refusals.substr(last);
    facts.erase(std::remove(facts.begin(), facts.end(), '\r'), facts.end());
    if (facts.size() > 1500) facts = facts.substr(0, 1500) + "\n...";
    for (char& c : facts)
        if ((static_cast<unsigned char>(c) < 0x20 && c != '\n') || static_cast<unsigned char>(c) > 0x7e) c = '?';
    const std::wstring url = issue_url(zip_name, "```\n" + facts + "\n```\n", true);
    patch::log("report: GitHub's page asked about: %ls", url.c_str());
    const bool open = MessageBoxW(owner, report_question_text(zip_name).c_str(), L"OpenLocoland",
                                  MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_SETFOREGROUND) == IDYES;
    answered(owner, open, path, url);
}

// At the start of LocoFix.log (locofix.cpp, before the exe is looked at).
void log_summary() {
    patch::log("---- summary for a problem report (the user's folder is written <user>; nothing else personal) ----");
    for (const std::string& line : summary_lines(false)) patch::log("%s", line.c_str());
    patch::log("---- end of the summary ----");
}

// After update_check.cpp (any place among the launcher's hooks: the button is placed by a posted message,
// when every row is in its place). Also error.log's lines masked (Log_Write).
void install_report() {
    g_dialog_box = *reinterpret_cast<DialogBoxParamA_t*>(IAT_DialogBoxParamA);
    void* dialog_box = reinterpret_cast<void*>(&DialogBoxParamA_report);
    patch::write(IAT_DialogBoxParamA, &dialog_box, sizeof dialog_box);
    add_launcher_relabel(&relabel);

    // Log_Write: mov eax,[esp+8] / sub esp,0x400
    static const uint8_t start[] = {0x8B, 0x44, 0x24, 0x08, 0x81, 0xEC, 0x00, 0x04, 0x00, 0x00};
    g_log_write = reinterpret_cast<LogWrite_t>(
        patch::hook(LOG_WRITE, start, sizeof start, reinterpret_cast<void*>(&log_write), "Log_Write"));
}
