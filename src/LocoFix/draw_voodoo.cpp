// The launcher's "...Try dgVoodoo2..." (the last line of its Graphics list, options.cpp): a small window that walks a
// player whose computer has trouble with LocoFixDraw through putting dgVoodoo2 by Dege into draw\dgVoodoo\, the
// drawing layer OpenLocoland drew through up to v0.2.14 (draw_gateway.cpp lists the folders of draw\).
//
//   1. "Open the page" opens dgVoodoo2's page in the player's browser; the player downloads the zip there.
//   2. "Choose the zip..." (a file window that starts in Downloads) or the zip dropped onto the window.
//   3. We take the two 32-bit files the game needs out of it, MS\x86\DDraw.dll and MS\x86\D3DImm.dll, into
//      draw\dgVoodoo\ with a layer.ini (the name with the version of the DLL's version resource, or of the zip's
//      name) and a dgVoodoo.conf with the settings OpenLocoland shipped up to v0.2.14 (external/dgVoodoo2/
//      dgVoodoo.conf); the launcher then lists the layer and picks it, and one sentence says that it is
//      somebody else's program, used at the player's own risk, and how to go back to LocoFixDraw.
//
// What it never does: download anything (no network request of ours - the page opens in the player's own browser),
// carry or host a copy of dgVoodoo2 (closed freeware with its own terms), or run anything of the zip (its control
// panel stays in it). Only the file the player chose is read; of it only the two DLLs and dgVoodoo.conf are unpacked
// (zip_read.h's `want`), and no path of the zip is used for writing: the names written are ours. The two DLLs are
// checked to be 32-bit (x86) PE DLLs whose version resource is dgVoodoo's.
//
// What it says when it cannot: not a zip; not dgVoodoo2's zip (no MS\x86\DDraw.dll and D3DImm.dll of dgVoodoo2);
// only 64-bit files; the zip cannot be read; the folder cannot be written. A draw\dgVoodoo\ that already holds
// DDraw.dll or D3DImm.dll is replaced only after a question, and only those two files and layer.ini: its
// dgVoodoo.conf (the player's settings) and any other file stay. When the game started on that dgVoodoo2 (its DLLs
// are loaded), its files cannot be replaced while the game runs: the window says how to do it.
//
// The files are written beside their place first (<name>.new) and moved over it when all of them are written, so
// a folder that cannot be written is left as it was.
#include "dialog_template.h"
#include "patch.h"
#include "zip_read.h"

#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cstring>
#include <cwctype>
#include <string>
#include <vector>

#pragma comment(lib, "comdlg32.lib")   // the file window; delay-loaded (build_locofix.py)

std::wstring launcher_text(const char* key, const wchar_t* fallback);   // language.cpp
void draw_layer_relist();                                               // draw_gateway.cpp

namespace {

constexpr wchar_t PAGE[] = L"https://dege.freeweb.hu/dgVoodoo2/";   // the author's page, as the guide gives it
constexpr char FOLDER[] = "dgVoodoo";                               // draw\dgVoodoo\, the folder an update moves an old install's into
constexpr size_t MAX_ZIP = 128u << 20;   // dgVoodoo2's zips are a few MB; anything this big is not one
constexpr size_t MAX_CONF = 1u << 20;

constexpr int ID_INTRO = 100, ID_STEP1 = 101, ID_OPEN = 102, ID_STEP2 = 103, ID_CHOOSE = 104, ID_STEP3 = 105,
              ID_STATUS = 106;

// The settings OpenLocoland's dgVoodoo.conf had up to v0.2.14 (external/dgVoodoo2/dgVoodoo.conf; why each, in
// docs/dev/build.md "Graphics and dgVoodoo"): set in the zip's own dgVoodoo.conf, every other line of it stays.
struct Setting {
    const char* section;
    const char* key;
    const char* value;
};
const Setting SETTINGS[] = {
    {"General", "FullScreenMode", "false"},
    {"General", "ScalingMode", "stretched_ar"},
    {"General", "KeepWindowAspectRatio", "true"},
    {"General", "CenterAppWindow", "true"},
    {"GeneralExt", "DesktopBitDepth", "16"},
    {"GeneralExt", "FullscreenAttributes", "fake"},
    {"DirectX", "AppControlledScreenMode", "true"},
    {"DirectX", "Bilinear2DOperations", "false"},
    {"DirectX", "dgVoodooWatermark", "false"},
};

enum class Tone { plain, error, done };

struct Window {
    bool added = false;   // a dgVoodoo2 was put into draw\dgVoodoo\ (the launcher picks it)
    Tone tone = Tone::plain;
};

// ---- texts ----

std::wstring text(const char* key, const wchar_t* fallback, const std::wstring& one = {}, const std::wstring& two = {}) {
    std::wstring t = launcher_text(key, fallback);
    for (size_t at; (at = t.find(L"%1")) != std::wstring::npos;) t.replace(at, 2, one);
    for (size_t at; (at = t.find(L"%2")) != std::wstring::npos;) t.replace(at, 2, two);
    return t;
}

std::wstring widen(const std::string& s, UINT page = CP_ACP) {
    std::wstring w(s.size() + 1, L'\0');
    const int n = MultiByteToWideChar(page, 0, s.c_str(), -1, &w[0], static_cast<int>(w.size()));
    w.resize(n > 0 ? static_cast<size_t>(n - 1) : 0);
    return w;
}

std::string narrow_utf8(const std::wstring& w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    s.resize(static_cast<size_t>(n - 1));
    return s;
}

// Windows' words for an error (in the system's language), without the line break at their end.
std::wstring system_error(DWORD code) {
    wchar_t* buffer = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                   reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    std::wstring t = buffer ? buffer : L"";
    LocalFree(buffer);
    while (!t.empty() && (t.back() == L'\n' || t.back() == L'\r' || t.back() == L' ' || t.back() == L'.')) t.pop_back();
    if (t.empty()) t = L"error " + std::to_wstring(code);
    return t;
}

std::wstring file_name(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

// ---- the zip ----

// The name of a file of the zip split at its slashes, in small letters.
std::vector<std::string> parts(const std::string& name) {
    std::vector<std::string> out(1);
    for (char c : name) {
        if (c == '/' || c == '\\') out.emplace_back();
        else out.back() += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    return out;
}

// `name` is MS\<arch>\<file> of the zip, under any folder.
bool is(const std::string& name, const char* arch, const char* file) {
    const std::vector<std::string> p = parts(name);
    const size_t n = p.size();
    return n >= 3 && p[n - 3] == "ms" && p[n - 2] == arch && p[n - 1] == file;
}

bool is_conf(const std::string& name) { return parts(name).back() == "dgvoodoo.conf"; }

uint32_t u16(const std::string& d, size_t at) { return zipfile::u16(d, at); }
uint32_t u32(const std::string& d, size_t at) { return zipfile::u32(d, at); }

// The machine of a PE DLL (0x14c x86, 0x8664 x64, 0xaa64 ARM64), 0 when `d` is not a DLL at all.
uint32_t dll_machine(const std::string& d) {
    if (d.size() < 0x40 || d[0] != 'M' || d[1] != 'Z') return 0;
    const size_t pe = u32(d, 0x3c);
    if (pe > d.size() || d.size() - pe < 26 || std::memcmp(d.data() + pe, "PE\0\0", 4) != 0) return 0;
    if (!(u16(d, pe + 22) & IMAGE_FILE_DLL)) return 0;
    return u16(d, pe + 4);
}

// `text` in UTF-16, as a version resource holds it.
std::string utf16(const char* text) {
    std::string w;
    for (; *text; ++text) {
        w += *text;
        w += '\0';
    }
    return w;
}

// dgVoodoo2's DLLs name themselves in their version resource: ProductName "dgVoodoo", FileDescription
// "dgVoodoo 2.87.5 - DirectDraw".
bool is_dgvoodoo(const std::string& d) { return d.find(utf16("dgVoodoo")) != std::string::npos; }

// The version of the FileDescription ("2.87.5"), empty when there is none.
std::string resource_version(const std::string& d) {
    const std::string mark = utf16("dgVoodoo ");
    for (size_t at = d.find(mark); at != std::string::npos; at = d.find(mark, at + 1)) {
        std::string v;
        for (size_t i = at + mark.size(); i + 1 < d.size() && d[i + 1] == 0 && ((d[i] >= '0' && d[i] <= '9') || d[i] == '.'); i += 2)
            v += d[i];
        while (!v.empty() && v.back() == '.') v.pop_back();
        if (!v.empty() && v[0] >= '0' && v[0] <= '9' && v.find('.') != std::string::npos) return v;
    }
    return {};
}

// The version in the author's name of the zip, dgVoodoo2_87_5.zip -> "2.87.5"; empty when the name is another.
std::string name_version(const std::wstring& zip) {
    std::wstring n = file_name(zip);
    for (wchar_t& c : n) c = static_cast<wchar_t>(std::towlower(c));
    const size_t at = n.find(L"dgvoodoo2_");
    if (at == std::wstring::npos) return {};
    std::string v = "2";
    for (size_t i = at + 10; i < n.size() && (std::iswdigit(n[i]) || n[i] == L'_'); ++i) v += n[i] == L'_' ? '.' : static_cast<char>(n[i]);
    while (!v.empty() && v.back() == '.') v.pop_back();
    return v.size() > 2 ? v : std::string();
}

// ---- dgVoodoo.conf ----

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// `key` of `section` set to `value` in an ini-shaped text: its line's value replaced (the padding before the "="
// kept), or a line added under the section, or the section added at the end.
void set_setting(std::string& text, const Setting& s, const char* eol) {
    std::string section;
    size_t header_end = std::string::npos;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(at, end - at));
        if (!line.empty() && line[0] == '[') {
            section = trim(line.substr(1, line.find(']') == std::string::npos ? std::string::npos : line.find(']') - 1));
            if (_stricmp(section.c_str(), s.section) == 0) header_end = end < text.size() ? end + 1 : end;
        } else if (_stricmp(section.c_str(), s.section) == 0 && !line.empty() && line[0] != ';') {
            const size_t eq = text.find('=', at);
            if (eq != std::string::npos && eq < end && _stricmp(trim(text.substr(at, eq - at)).c_str(), s.key) == 0) {
                size_t value_end = end;
                if (value_end > at && text[value_end - 1] == '\r') --value_end;
                text.replace(eq + 1, value_end - eq - 1, std::string(" ") + s.value);
                return;
            }
        }
        at = end + 1;
    }
    const std::string line = std::string(s.key) + " = " + s.value + eol;
    if (header_end != std::string::npos) {
        if (header_end == text.size() && !text.empty() && text.back() != '\n') text += eol;
        text.insert(header_end == text.size() ? text.size() : header_end, line);
    } else {
        if (!text.empty() && text.back() != '\n') text += eol;
        text += std::string(eol) + "[" + s.section + "]" + eol + line;
    }
}

// The dgVoodoo.conf to write: the zip's own (that version's every setting, its defaults) with OpenLocoland's
// settings set in it, or - when the zip has none or not a text one - our settings alone.
std::string make_conf(const std::string* zip_conf) {
    std::string text;
    if (zip_conf && zip_conf->size() < MAX_CONF && zip_conf->find("[General]") != std::string::npos &&
        zip_conf->find('\0') == std::string::npos)
        text = *zip_conf;
    const char* eol = text.empty() || text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    for (const Setting& s : SETTINGS) set_setting(text, s, eol);
    return text;
}

// ---- writing ----

bool exists(const std::string& path) {
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool write_file(const std::string& path, const std::string& data, DWORD& error) {
    HANDLE f = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        return false;
    }
    DWORD written = 0;
    const BOOL ok = WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) && written == data.size();
    if (!ok) error = GetLastError();
    CloseHandle(f);
    if (!ok) DeleteFileA(path.c_str());
    return ok != FALSE;
}

struct Out {
    const char* name;
    const std::string* data;
};

// Every file written as <name>.new and then moved over <name>; false with `error` when one could not be, and
// then no .new of ours is left behind.
bool write_files(const std::string& folder, const std::vector<Out>& files, DWORD& error) {
    const std::string draw = patch::game_folder() + "draw";
    if (!CreateDirectoryA(draw.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        error = GetLastError();
        return false;
    }
    if (!CreateDirectoryA(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        error = GetLastError();
        return false;
    }
    size_t written = 0;
    for (; written < files.size(); ++written)
        if (!write_file(folder + files[written].name + ".new", *files[written].data, error)) break;
    if (written < files.size()) {
        for (size_t i = 0; i < written; ++i) DeleteFileA((folder + files[i].name + ".new").c_str());
        return false;
    }
    bool ok = true;
    for (const Out& f : files) {
        const std::string to = folder + f.name, from = to + ".new";
        if (ok && !MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            error = GetLastError();
            ok = false;
        }
        if (!ok) DeleteFileA(from.c_str());
    }
    return ok;
}

// The name the launcher lists a draw\dgVoodoo\ under (its layer.ini, else the folder's name).
std::wstring listed_name(const std::string& folder) {
    char name[128] = {};
    GetPrivateProfileStringA("layer", "name", FOLDER, name, sizeof name, (folder + "layer.ini").c_str());
    return widen(name);
}

// ---- the steps ----

void say(HWND dialog, Window& w, Tone tone, const std::wstring& message) {
    w.tone = tone;
    SetDlgItemTextW(dialog, ID_STATUS, message.c_str());
    InvalidateRect(GetDlgItem(dialog, ID_STATUS), nullptr, TRUE);
    if (tone == Tone::error) MessageBeep(MB_ICONWARNING);
}

std::string read_whole(const std::wstring& path, bool& too_big) {
    too_big = false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER size = {};
    std::string data;
    if (GetFileSizeEx(f, &size) && size.QuadPart > static_cast<LONGLONG>(MAX_ZIP)) {
        too_big = true;
    } else if (size.QuadPart > 0) {
        data.resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        if (!ReadFile(f, &data[0], static_cast<DWORD>(data.size()), &got, nullptr) || got != data.size()) data.clear();
    }
    CloseHandle(f);
    return data;
}

// Step 3: the zip the player chose (or dropped).
void add_from_zip(HWND dialog, Window& w, const std::wstring& path) {
    const std::wstring shown = file_name(path);
    patch::log("dgVoodoo2 window: the zip %s chosen", narrow_utf8(shown).c_str());
    bool too_big = false;
    const std::string z = read_whole(path, too_big);
    if (z.size() < 22 || z[0] != 'P' || z[1] != 'K') {
        patch::log("dgVoodoo2 window: %s", too_big ? "too big for dgVoodoo2's zip" : "not a zip");
        say(dialog, w, Tone::error,
            too_big ? text("voodoo_not_voodoo",
                           L"This is not dgVoodoo2's zip: it has no 32-bit DDraw.dll and D3DImm.dll of dgVoodoo2 in its "
                           L"MS\\x86 folder. Download the zip from the page of step 1.")
                    : text("voodoo_not_zip", L"%1 is not a zip file. Choose the zip you downloaded from dgVoodoo2's page.", shown));
        return;
    }
    std::vector<zipfile::Entry> entries;
    std::string error;
    bool has_64 = false;
    const bool read = zipfile::read_zip(z, entries, error, [&](const std::string& name) {
        if (is(name, "x64", "ddraw.dll") || is(name, "arm64", "ddraw.dll")) has_64 = true;
        return is(name, "x86", "ddraw.dll") || is(name, "x86", "d3dimm.dll") || is_conf(name);
    });
    if (!read) {
        patch::log("dgVoodoo2 window: the zip cannot be read (%s)", error.c_str());
        say(dialog, w, Tone::error,
            error == "not a zip file"
                ? text("voodoo_not_zip", L"%1 is not a zip file. Choose the zip you downloaded from dgVoodoo2's page.", shown)
                : text("voodoo_damaged", L"The zip is damaged and cannot be read. Download it again from the page of step 1."));
        return;
    }
    // the file nearest the zip's top when one is there more than once
    const zipfile::Entry *ddraw = nullptr, *d3dimm = nullptr, *conf = nullptr;
    auto nearer = [](const zipfile::Entry* have, const zipfile::Entry& e) { return !have || parts(e.name).size() < parts(have->name).size(); };
    for (const zipfile::Entry& e : entries) {
        if (is(e.name, "x86", "ddraw.dll") && nearer(ddraw, e)) ddraw = &e;
        if (is(e.name, "x86", "d3dimm.dll") && nearer(d3dimm, e)) d3dimm = &e;
        if (is_conf(e.name) && nearer(conf, e)) conf = &e;
    }
    const uint32_t m1 = ddraw ? dll_machine(ddraw->data) : 0, m2 = d3dimm ? dll_machine(d3dimm->data) : 0;
    const bool wide = m1 == IMAGE_FILE_MACHINE_AMD64 || m2 == IMAGE_FILE_MACHINE_AMD64 || m1 == 0xaa64 || m2 == 0xaa64;
    if (((!ddraw || !d3dimm) && has_64) || wide) {
        patch::log("dgVoodoo2 window: only 64-bit files (MS\\x86: DDraw.dll %s, D3DImm.dll %s)", ddraw ? "64-bit" : "missing",
                   d3dimm ? "there" : "missing");
        say(dialog, w, Tone::error,
            text("voodoo_64bit",
                 L"This zip holds only 64-bit files of dgVoodoo2. Locoland is a 32-bit game and needs the ones in the MS\\x86 "
                 L"folder of the full zip: download it from the page of step 1."));
        return;
    }
    if (!ddraw || !d3dimm || m1 != IMAGE_FILE_MACHINE_I386 || m2 != IMAGE_FILE_MACHINE_I386 || !is_dgvoodoo(ddraw->data) ||
        !is_dgvoodoo(d3dimm->data)) {
        patch::log("dgVoodoo2 window: not dgVoodoo2's zip (MS\\x86\\DDraw.dll %s, D3DImm.dll %s)",
                   !ddraw ? "missing" : m1 != IMAGE_FILE_MACHINE_I386 ? "not a 32-bit DLL" : is_dgvoodoo(ddraw->data) ? "dgVoodoo2's" : "not dgVoodoo2's",
                   !d3dimm ? "missing" : m2 != IMAGE_FILE_MACHINE_I386 ? "not a 32-bit DLL" : is_dgvoodoo(d3dimm->data) ? "dgVoodoo2's" : "not dgVoodoo2's");
        say(dialog, w, Tone::error,
            text("voodoo_not_voodoo",
                 L"This is not dgVoodoo2's zip: it has no 32-bit DDraw.dll and D3DImm.dll of dgVoodoo2 in its MS\\x86 "
                 L"folder. Download the zip from the page of step 1."));
        return;
    }
    std::string version = resource_version(ddraw->data);
    if (version.empty()) version = name_version(path);
    const std::string name = version.empty() ? std::string("dgVoodoo2") : "dgVoodoo " + version;

    const std::string folder = patch::game_folder() + "draw\\" + FOLDER + "\\";
    // the game started on this dgVoodoo2: its DLLs are loaded and cannot be replaced while it runs
    if (GetModuleHandleA((folder + "DDraw.dll").c_str()) || GetModuleHandleA((folder + "D3DImm.dll").c_str())) {
        patch::log("dgVoodoo2 window: draw\\dgVoodoo\\ is the layer the game started on - not replaced");
        say(dialog, w, Tone::error,
            text("voodoo_in_use",
                 L"The game started on the dgVoodoo2 of draw\\dgVoodoo, so its files cannot be replaced while it runs. Pick "
                 L"LocoFixDraw under Graphics, press OK, quit the game and start it again; then add the new one here."));
        return;
    }
    if (exists(folder + "DDraw.dll") || exists(folder + "D3DImm.dll")) {
        const std::wstring question = text("voodoo_replace",
                                           L"draw\\dgVoodoo already holds %1. Replace it with %2 from this zip? Its settings "
                                           L"(dgVoodoo.conf) and any other file of the folder stay as they are.",
                                           listed_name(folder), widen(name));
        if (MessageBoxW(dialog, question.c_str(), L"OpenLocoland", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
            patch::log("dgVoodoo2 window: draw\\dgVoodoo\\ is there already - kept (the player said no)");
            say(dialog, w, Tone::plain, text("voodoo_kept", L"Nothing changed: draw\\dgVoodoo stays as it was."));
            return;
        }
    }
    std::string ini = "[layer]\r\nname = " + name + "\r\nfile = DDraw.dll\r\nnote = dgVoodoo2 by Dege, added in the launcher from the zip "
                      "the player downloaded\r\n";
    std::vector<Out> files = {{"DDraw.dll", &ddraw->data}, {"D3DImm.dll", &d3dimm->data}, {"layer.ini", &ini}};
    const bool keep_conf = exists(folder + "dgVoodoo.conf");
    const std::string conf_text = keep_conf ? std::string() : make_conf(conf ? &conf->data : nullptr);
    if (!keep_conf) files.push_back({"dgVoodoo.conf", &conf_text});
    DWORD code = 0;
    if (!write_files(folder, files, code)) {
        patch::log("dgVoodoo2 window: draw\\dgVoodoo\\ cannot be written (error %lu)", code);
        say(dialog, w, Tone::error,
            text("voodoo_write",
                 L"OpenLocoland cannot write into draw\\dgVoodoo of the game folder (%1). Check that the folder is not "
                 L"read-only and that no other program has its files open, then try again.",
                 system_error(code)));
        return;
    }
    patch::log("dgVoodoo2 window: %s put into draw\\dgVoodoo\\ (DDraw.dll %u bytes, D3DImm.dll %u bytes; dgVoodoo.conf %s)", name.c_str(),
               static_cast<unsigned>(ddraw->data.size()), static_cast<unsigned>(d3dimm->data.size()),
               keep_conf ? "kept as it was" : conf ? "the zip's, with OpenLocoland's settings" : "OpenLocoland's settings alone (none in the zip)");
    draw_layer_relist();
    w.added = true;
    say(dialog, w, Tone::done,
        text("voodoo_done",
             L"Done: %1 is in draw\\dgVoodoo and picked under Graphics - press OK to play on it. It is somebody else's "
             L"program, used at your own risk; to go back, pick LocoFixDraw under Graphics.",
             widen(name)));
    SetFocus(GetDlgItem(dialog, IDCANCEL));
}

std::wstring downloads_folder() {
    PWSTR path = nullptr;
    std::wstring folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &path))) folder = path;
    CoTaskMemFree(path);
    return folder;
}

void choose_zip(HWND dialog, Window& w) {
    wchar_t file[MAX_PATH * 2] = {};
    const std::wstring start = downloads_folder();
    std::wstring filter = text("voodoo_filter", L"Zip files") + L" (*.zip)";
    filter += L'\0';
    filter += L"*.zip";
    filter += L'\0';
    filter += L'\0';
    OPENFILENAMEW o = {};
    o.lStructSize = sizeof o;
    o.hwndOwner = dialog;
    o.lpstrFilter = filter.c_str();
    o.lpstrFile = file;
    o.nMaxFile = static_cast<DWORD>(sizeof file / sizeof file[0]);
    o.lpstrInitialDir = start.empty() ? nullptr : start.c_str();
    o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (GetOpenFileNameW(&o)) add_from_zip(dialog, w, file);
}

INT_PTR CALLBACK window_proc(HWND dialog, UINT m, WPARAM wp, LPARAM lp) {
    Window* w = reinterpret_cast<Window*>(GetWindowLongPtrW(dialog, DWLP_USER));
    switch (m) {
    case WM_INITDIALOG: {
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        SetWindowTextW(dialog, text("voodoo_title", L"Add dgVoodoo2").c_str());
        SetDlgItemTextW(dialog, ID_INTRO,
                        text("voodoo_intro",
                             L"dgVoodoo2 by Dege is another drawing layer: try it when, with LocoFixDraw, the game's picture is "
                             L"wrong or slow on your computer or the game is not stable. It is not ours to hand out, so you get "
                             L"it from its author's page.")
                            .c_str());
        SetDlgItemTextW(dialog, ID_STEP1, text("voodoo_step1", L"1. Open dgVoodoo2's page and download its newest zip.").c_str());
        SetDlgItemTextW(dialog, ID_OPEN, text("voodoo_open", L"Open the page").c_str());
        SetDlgItemTextW(dialog, ID_STEP2, text("voodoo_step2", L"2. Choose the zip you downloaded, or drop it onto this window.").c_str());
        SetDlgItemTextW(dialog, ID_CHOOSE, text("voodoo_choose", L"Choose the zip...").c_str());
        SetDlgItemTextW(dialog, ID_STEP3,
                        text("voodoo_step3",
                             L"3. OpenLocoland takes the two 32-bit files the game needs out of the zip and adds dgVoodoo2 "
                             L"under Graphics. Nothing in the zip is run.")
                            .c_str());
        SetDlgItemTextW(dialog, IDCANCEL, text("voodoo_close", L"Close").c_str());
        DragAcceptFiles(dialog, TRUE);
        patch::log("dgVoodoo2 window: opened");
        return TRUE;
    }
    case WM_DROPFILES: {
        HDROP drop = reinterpret_cast<HDROP>(wp);
        wchar_t file[MAX_PATH * 2] = {};
        const UINT n = DragQueryFileW(drop, 0, file, static_cast<UINT>(sizeof file / sizeof file[0]));
        DragFinish(drop);
        if (n && w) add_from_zip(dialog, *w, file);
        return TRUE;
    }
    case WM_CTLCOLORSTATIC:
        if (w && reinterpret_cast<HWND>(lp) == GetDlgItem(dialog, ID_STATUS) && w->tone != Tone::plain) {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetTextColor(dc, w->tone == Tone::error ? RGB(0xb0, 0x10, 0x10) : RGB(0x10, 0x70, 0x20));
            SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
            return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_BTNFACE));
        }
        return FALSE;
    case WM_COMMAND:
        if (!w) return FALSE;
        if (LOWORD(wp) == ID_OPEN && HIWORD(wp) == BN_CLICKED) {
            patch::log("dgVoodoo2 window: the author's page opened in the browser");
            ShellExecuteW(dialog, L"open", PAGE, nullptr, nullptr, SW_SHOWNORMAL);
            return TRUE;
        }
        if (LOWORD(wp) == ID_CHOOSE && HIWORD(wp) == BN_CLICKED) {
            choose_zip(dialog, *w);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL || LOWORD(wp) == IDOK) {
            EndDialog(dialog, w->added ? 1 : 0);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

}  // namespace

// The launcher's "...Try dgVoodoo2..." (options.cpp): the window, modal over the launcher. True when a dgVoodoo2 was put
// into draw\, with `id` the layer's id (its folder's name) for the launcher to pick.
bool add_dgvoodoo_window(HWND owner, std::string* id) {
    using dialog::DialogTemplate;
    const short W = 250, TEXT_W = 160, BUTTON_X = 172, BUTTON_W = 71;
    DialogTemplate t(L"Add dgVoodoo2", W, 186);
    t.item(dialog::STATIC, L"", ID_INTRO, SS_LEFT, 7, 7, W - 14, 34);
    t.item(dialog::STATIC, L"", ID_STEP1, SS_LEFT, 7, 47, TEXT_W, 18);
    t.item(dialog::BUTTON, L"", ID_OPEN, BS_PUSHBUTTON | WS_TABSTOP, BUTTON_X, 46, BUTTON_W, 14);
    t.item(dialog::STATIC, L"", ID_STEP2, SS_LEFT, 7, 69, TEXT_W, 18);
    t.item(dialog::BUTTON, L"", ID_CHOOSE, BS_DEFPUSHBUTTON | WS_TABSTOP, BUTTON_X, 68, BUTTON_W, 14);
    t.item(dialog::STATIC, L"", ID_STEP3, SS_LEFT, 7, 91, W - 14, 26);
    t.item(dialog::STATIC, L"", ID_STATUS, SS_LEFT, 7, 119, W - 14, 42);   // five lines: the longest messages (Russian) take that many
    t.item(dialog::BUTTON, L"", IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, W - 57, 165, 50, 14);
    Window w;
    DialogBoxIndirectParamW(GetModuleHandleW(nullptr), t.get(), owner, window_proc, reinterpret_cast<LPARAM>(&w));
    if (w.added && id) *id = FOLDER;
    return w.added;
}
