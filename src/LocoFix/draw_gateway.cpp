// The gateway of the drawing layers: the one place that decides who answers the exe's two DDRAW imports,
// DirectDrawCreateEx (0x47501c) and DirectDrawEnumerateExA (0x475020) - the engine reaches DirectDraw and Direct3D 7
// only through them.
//
// The layers, as the launcher's Graphics list shows them (options.cpp):
//   - LocoFixDraw, LocoFix's own (draw_layer.cpp): first, the default, the one OpenLocoland supports and tests;
//   - every folder of draw\ in the game folder that holds a layer: draw\<name>\ with its DLLs and a short description,
//     layer.ini ([layer] name = what the list shows, file = the DLL that exports the two functions, note = a line for
//     the player; without a description the folder's name and DDraw.dll) - somebody else's program, put there by the
//     player, by hand or for dgVoodoo2 through the launcher's "...Try dgVoodoo2..." from the zip the player downloaded
//     (draw_voodoo.cpp; an update of an install up to v0.2.14 moved its dgVoodoo2 into draw\dgVoodoo\, build.py);
//   - a DDraw.dll beside the exe that is not Windows' own (the exe's import loads it at start), and under Wine, Wine's
//     own DirectDraw.
// An outside layer's DLL is loaded by its full path when it is chosen, after the other DLLs of its folder (dgVoodoo2's
// DDraw.dll asks for D3DImm.dll by its name, which then finds the one loaded), with its folder as the DLL directory.
// The exe's static import still loads a DDRAW.dll at start - Windows' own when nothing lies beside the exe -, unused
// while another layer answers.
//
// The choice is DrawLayer (text) in the game's key: "LocoFixDraw" or the folder's name. Without one (an install up to
// v0.2.14) it comes from the old Graphics choice, GraphicsApi: 1 or 2 (dgVoodoo2 on DirectX 11 / 12, which a player
// picked for a reason - a card that drew white textures otherwise) is draw\dgVoodoo\ when it is there, with that
// OutputAPI written into its dgVoodoo.conf; 0 (Automatic, which every launcher's OK saved), 3 (LocoFixDraw) or none is
// LocoFixDraw. It is decided at the game's first DirectDraw call (the enumeration before the launcher) and again at the
// launcher's OK, before the game makes its DirectDraw.
//
// When LocoFixDraw can make no Direct3D 11 device at all - not even WARP - it says so (LocoFix.log, and a message
// unless in test mode) and the game draws through the first outside layer there is: a folder of draw\, a DDraw.dll
// beside the exe, or else Windows' own DirectDraw.
//
// The fixes of ours that do dgVoodoo2's lock rule without a lock (perf.h, fixes 58-61, 104, 106-108) stay on where
// the rule is known - LocoFixDraw keeps it to the pixel, dgVoodoo2 is the layer it was measured on - and give way to
// the engine's own locks under any other layer (perf::g_unknown_lock_rule). LocoFix.log names the layer in use in one
// line, which problem reports quote: "drawing layer: ...".
#include "draw_layer.h"
#include "patch.h"
#include "perf.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

std::wstring launcher_text(const char* key, const wchar_t* fallback);   // language.cpp

namespace {

constexpr uintptr_t IAT_DirectDrawCreateEx = 0x47501c;
constexpr uintptr_t IAT_DirectDrawEnumerateExA = 0x475020;
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland";
constexpr char OURS[] = "LocoFixDraw";
constexpr char BESIDE[] = "?beside";   // a DDraw.dll beside the exe
constexpr char SYSTEM[] = "?system";   // Windows' (Wine's) own DirectDraw
constexpr char DGVOODOO[] = "dgVoodoo";
// dgVoodoo2's OutputAPI for the old GraphicsApi 1 and 2
const char* const OUTPUT_API[] = {"bestavailable", "d3d11_fl11_0", "d3d12_fl11_0"};

using DirectDrawCreateEx_t = HRESULT(WINAPI*)(GUID*, LPVOID*, REFIID, IUnknown*);
using DirectDrawEnumerateExA_t = HRESULT(WINAPI*)(LPDDENUMCALLBACKEXA, LPVOID, DWORD);

struct Layer {
    std::string id;     // OURS, a folder of draw\, BESIDE or SYSTEM
    std::wstring name;  // what the launcher shows
    std::string folder, dll;   // an outside layer's folder (with a backslash at its end) and its DLL's name
    std::string note;
    bool dgvoodoo = false;     // its DLL is dgVoodoo2's: the lock rule of our fixes is its own
    bool loaded = false;
    DirectDrawCreateEx_t create = nullptr;
    DirectDrawEnumerateExA_t enumerate = nullptr;
};

std::vector<Layer> g_layers;
bool g_listed = false;
DirectDrawCreateEx_t g_import_create = nullptr;   // what the exe's import loaded
DirectDrawEnumerateExA_t g_import_enumerate = nullptr;
size_t g_current = 0;   // who answers (an index of g_layers)
bool g_decided = false;

bool test_mode() {
    char value[8] = {};
    return GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
}

std::wstring widen(const std::string& s) {
    std::wstring w(s.size() + 1, L'\0');
    const int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &w[0], static_cast<int>(w.size()));
    w.resize(n > 0 ? n - 1 : 0);
    return w;
}

bool file_has(const std::string& path, const char* text) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<char> data;
    char buffer[65536];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) data.insert(data.end(), buffer, buffer + n);
    std::fclose(f);
    const size_t len = std::strlen(text);
    std::string wide;   // the same in UTF-16, as a version resource holds it (dgVoodoo2's DDraw.dll has it only so)
    for (size_t i = 0; i < len; ++i) {
        wide += text[i];
        wide += '\0';
    }
    for (size_t i = 0; i + len <= data.size(); ++i) {
        if (std::memcmp(&data[i], text, len) == 0) return true;
        if (i + wide.size() <= data.size() && std::memcmp(&data[i], wide.data(), wide.size()) == 0) return true;
    }
    return false;
}

std::string module_path(HMODULE m) {
    char path[MAX_PATH] = {};
    GetModuleFileNameA(m, path, MAX_PATH);
    return path;
}

std::string read_text(const char* name) {
    HKEY key;
    char value[260] = {};
    DWORD size = sizeof value - 1, type = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return {};
    if (RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(value), &size) != ERROR_SUCCESS || type != REG_SZ)
        value[0] = 0;
    RegCloseKey(key);
    return value;
}

bool read_dword(const char* name, DWORD& value) {
    HKEY key;
    DWORD size = sizeof value, type = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    const LONG r = RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_DWORD;
}

void save_choice(const std::string& id) {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExA(key, "DrawLayer", 0, REG_SZ, reinterpret_cast<const BYTE*>(id.c_str()), static_cast<DWORD>(id.size() + 1));
    // the old value as an older LocoFix reads it: 3 its own layer (which it called LocoFixDraw too), else Automatic
    const DWORD old = id == OURS ? 3 : 0;
    RegSetValueExA(key, "GraphicsApi", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&old), sizeof old);
    RegCloseKey(key);
}

bool under_wine() {
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    return ntdll && GetProcAddress(ntdll, "wine_get_version");
}

// The description of a folder of draw\: [layer] name, file, note. False when the folder holds no layer.
bool read_folder(const std::string& game, const std::string& folder_name, Layer& layer) {
    const std::string folder = game + "draw\\" + folder_name + "\\";
    const std::string info = folder + "layer.ini";
    char name[128] = {}, file[MAX_PATH] = {}, note[256] = {};
    GetPrivateProfileStringA("layer", "name", folder_name.c_str(), name, sizeof name, info.c_str());
    GetPrivateProfileStringA("layer", "file", "DDraw.dll", file, sizeof file, info.c_str());
    GetPrivateProfileStringA("layer", "note", "", note, sizeof note, info.c_str());
    if (std::strpbrk(file, "\\/:")) return false;   // a file of the folder itself, nothing elsewhere
    const DWORD a = GetFileAttributesA((folder + file).c_str());
    if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)) return false;
    layer.id = folder_name;
    layer.name = widen(name);
    layer.folder = folder;
    layer.dll = file;
    layer.note = note;
    layer.dgvoodoo = file_has(folder + file, "dgVoodoo");
    return true;
}

void list_layers() {
    if (g_listed) return;
    g_listed = true;
    Layer ours;
    ours.id = OURS;
    ours.name = L"LocoFixDraw";
    ours.loaded = true;
    g_layers.push_back(ours);
    const std::string game = patch::game_folder();
    WIN32_FIND_DATAA found;
    HANDLE find = FindFirstFileA((game + "draw\\*").c_str(), &found);
    if (find != INVALID_HANDLE_VALUE) {
        std::vector<std::string> folders;
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && found.cFileName[0] != '.') folders.push_back(found.cFileName);
        } while (FindNextFileA(find, &found));
        FindClose(find);
        std::sort(folders.begin(), folders.end(), [](const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) < 0; });
        for (const std::string& f : folders) {
            Layer l;
            if (read_folder(game, f, l)) g_layers.push_back(l);
            else patch::log("drawing layers: draw\\%s\\ holds no layer (no DLL its layer.ini names, or DDraw.dll) - not listed", f.c_str());
        }
    }
    // the DDraw.dll the exe's import loaded: beside the exe (not Windows' own), or Wine's own under Wine
    HMODULE ddraw = GetModuleHandleA("ddraw.dll");
    const std::string path = ddraw ? module_path(ddraw) : std::string();
    const size_t slash = path.find_last_of('\\');
    const bool beside = slash != std::string::npos && _stricmp(path.substr(0, slash + 1).c_str(), game.c_str()) == 0;
    if (beside) {
        Layer l;
        l.id = BESIDE;
        l.name = launcher_text("draw_beside", L"DDraw.dll beside the game");
        l.folder = game;
        l.dll = "DDraw.dll";
        l.dgvoodoo = file_has(path, "dgVoodoo");
        l.loaded = true;
        l.create = g_import_create;
        l.enumerate = g_import_enumerate;
        g_layers.push_back(l);
    }
    Layer sys;
    sys.id = SYSTEM;
    sys.name = under_wine() ? launcher_text("draw_wine", L"Wine's own DirectDraw") : L"Windows DirectDraw";
    sys.loaded = !beside;
    sys.create = beside ? nullptr : g_import_create;
    sys.enumerate = beside ? nullptr : g_import_enumerate;
    g_layers.push_back(sys);   // the last resort; shown in the list only under Wine (draw_layer_list)
    std::string names;
    for (const Layer& l : g_layers) {
        if (!names.empty()) names += ", ";
        names += l.id == OURS ? "LocoFixDraw" : l.id == SYSTEM ? (under_wine() ? "Wine's own" : "Windows' own") : l.id == BESIDE ? "DDraw.dll beside the exe" : "draw\\" + l.id;
    }
    patch::log("drawing layers: %s (the exe's DDRAW.dll: %s)", names.c_str(), path.empty() ? "none" : patch::mask_user(path).c_str());
}

int find(const std::string& id) {
    for (size_t i = 0; i < g_layers.size(); ++i)
        if (_stricmp(g_layers[i].id.c_str(), id.c_str()) == 0) return static_cast<int>(i);
    return -1;
}

// An outside layer's DLL, by its full path: the folder's other DLLs first, the folder as the DLL directory.
bool load(Layer& l) {
    if (l.loaded) return l.create && l.enumerate;
    l.loaded = true;
    if (l.folder.empty()) return false;
    SetDllDirectoryA(l.folder.c_str());
    WIN32_FIND_DATAA found;
    HANDLE find_handle = FindFirstFileA((l.folder + "*.dll").c_str(), &found);
    if (find_handle != INVALID_HANDLE_VALUE) {
        do {
            if (_stricmp(found.cFileName, l.dll.c_str()) != 0)
                LoadLibraryExA((l.folder + found.cFileName).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        } while (FindNextFileA(find_handle, &found));
        FindClose(find_handle);
    }
    HMODULE m = LoadLibraryExA((l.folder + l.dll).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m) {
        patch::log("drawing layer draw\\%s\\%s could not be loaded (error %lu)", l.id.c_str(), l.dll.c_str(), GetLastError());
        return false;
    }
    l.create = reinterpret_cast<DirectDrawCreateEx_t>(GetProcAddress(m, "DirectDrawCreateEx"));
    l.enumerate = reinterpret_cast<DirectDrawEnumerateExA_t>(GetProcAddress(m, "DirectDrawEnumerateExA"));
    if (!l.create || !l.enumerate) {
        patch::log("drawing layer draw\\%s\\%s has no DirectDrawCreateEx / DirectDrawEnumerateExA - not used", l.id.c_str(), l.dll.c_str());
        return false;
    }
    return true;
}

// The old Graphics choice (GraphicsApi 1 / 2: dgVoodoo2 on DirectX 11 / 12) into draw\dgVoodoo\dgVoodoo.conf.
void write_output_api(const Layer& l, DWORD api) {
    const std::string path = l.folder + "dgVoodoo.conf";
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return;
    std::string text;
    char buffer[4096];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) text.append(buffer, n);
    std::fclose(f);
    const size_t at = text.find("\nOutputAPI");
    const size_t eq = at == std::string::npos ? at : text.find('=', at);
    if (eq == std::string::npos) return;
    size_t end = text.find_first_of("\r\n", eq);
    if (end == std::string::npos) end = text.size();
    const std::string want = std::string(" ") + OUTPUT_API[api];
    if (text.compare(eq + 1, end - eq - 1, want) == 0) return;
    text.replace(eq + 1, end - eq - 1, want);
    f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    patch::log("drawing layer: draw\\%s\\dgVoodoo.conf OutputAPI set to %s (the old Graphics choice)", l.id.c_str(), OUTPUT_API[api]);
}

// The layer the player chose (DrawLayer), or the one the old Graphics choice stands for.
int chosen() {
    const std::string saved = read_text("DrawLayer");
    if (!saved.empty()) {
        const int i = find(saved);
        if (i >= 0 && (g_layers[i].id != SYSTEM || under_wine())) return i;
        patch::log("drawing layer: the chosen %s is not there any more - LocoFixDraw", saved.c_str());
        return 0;
    }
    DWORD api = 0;
    if (read_dword("GraphicsApi", api) && (api == 1 || api == 2)) {
        const int i = find(DGVOODOO);
        if (i >= 0) {
            write_output_api(g_layers[i], api);
            patch::log("drawing layer: the old Graphics choice (dgVoodoo2, %s) is draw\\%s\\", api == 1 ? "DirectX 11" : "DirectX 12",
                       g_layers[i].id.c_str());
            return i;
        }
    }
    return 0;
}

void log_in_use() {
    const Layer& l = g_layers[g_current];
    if (l.id == OURS) {
        patch::log("drawing layer: LocoFixDraw (OpenLocoland's own)");
    } else if (l.id == SYSTEM) {
        patch::log("drawing layer: %s (not OpenLocoland's - only LocoFixDraw is supported)",
                   under_wine() ? "Wine's own DirectDraw" : "Windows' own DirectDraw");
    } else {
        patch::log("drawing layer: %s - %s%s, somebody else's program (only LocoFixDraw is supported)%s%s",
                   l.id == BESIDE ? "a DDraw.dll beside the exe" : ("draw\\" + l.id).c_str(),
                   patch::mask_user(l.folder).c_str(), l.dll.c_str(), l.dgvoodoo ? ", dgVoodoo2's" : "",
                   l.note.empty() ? "" : (" (" + l.note + ")").c_str());
    }
    perf::g_unknown_lock_rule = !(l.id == OURS || l.dgvoodoo);
    if (perf::g_unknown_lock_rule)
        patch::log("drawing layer: its lock rule is not known - the fixes that do dgVoodoo2's without a lock (58-61, 104, "
                   "106-108) leave the locks to the engine");
}

// Makes `index` the layer that answers; an outside one that cannot be loaded leaves LocoFixDraw.
void use(size_t index) {
    if (index != 0 && !load(g_layers[index])) index = 0;
    g_current = index;
    log_in_use();
}

void decide() {
    if (g_decided) return;
    g_decided = true;
    list_layers();
    use(static_cast<size_t>(chosen()));
}

// LocoFixDraw could make no device: the first outside layer there is, said plainly.
void fall_back(const std::string& why) {
    size_t to = g_layers.size() - 1;   // Windows' own (or Wine's)
    for (size_t i = 1; i < g_layers.size(); ++i)
        if (load(g_layers[i])) {
            to = i;
            break;
        }
    const Layer& l = g_layers[to];
    const std::wstring name = l.id == SYSTEM ? (under_wine() ? launcher_text("draw_wine", L"Wine's own DirectDraw") : L"Windows DirectDraw") : l.name;
    patch::log("LocoFixDraw: cannot draw on this computer (%s) - the game draws through %s", why.c_str(),
               l.id == SYSTEM ? "Windows' own DirectDraw" : ("the layer " + l.id).c_str());
    g_current = to;
    log_in_use();
    if (!test_mode()) {
        std::wstring text = launcher_text("draw_no_device",
                                          L"OpenLocoland's drawing (LocoFixDraw) needs Direct3D 11, which this computer could not give. "
                                          L"The game draws through %s now. Other drawing layers: see \"Other drawing layers\" in the guide.");
        const size_t at = text.find(L"%s");
        if (at != std::wstring::npos) text.replace(at, 2, name);
        MessageBoxW(nullptr, text.c_str(), L"OpenLocoland", MB_OK | MB_ICONWARNING);
    }
}

HRESULT WINAPI create_ex(GUID* guid, LPVOID* out, REFIID iid, IUnknown* outer) {
    decide();
    if (g_current == 0) {
        std::string why;
        if (drawl::start_backend(&why)) return drawl::create(guid, out, iid, outer);
        fall_back(why);
    }
    const Layer& l = g_layers[g_current];
    return l.create ? l.create(guid, out, iid, outer) : DDERR_NODIRECTDRAWHW;
}

HRESULT WINAPI enumerate_ex(LPDDENUMCALLBACKEXA callback, LPVOID context, DWORD flags) {
    decide();
    if (g_current == 0) {
        std::string why;
        if (drawl::start_backend(&why)) return drawl::enumerate(callback, context, flags);
        fall_back(why);
    }
    const Layer& l = g_layers[g_current];
    return l.enumerate ? l.enumerate(callback, context, flags) : DDERR_NODIRECTDRAWHW;
}

}  // namespace

// The exe's two imports to the gateway (DllMain, before the census and the surface log of test mode, which answer
// them in front of it). Nothing is loaded or decided here: at the game's first DirectDraw call (decide).
void install_draw_layer() {
    g_import_create = *reinterpret_cast<DirectDrawCreateEx_t*>(IAT_DirectDrawCreateEx);
    g_import_enumerate = *reinterpret_cast<DirectDrawEnumerateExA_t*>(IAT_DirectDrawEnumerateExA);
    void* create = reinterpret_cast<void*>(&create_ex);
    void* enumerate = reinterpret_cast<void*>(&enumerate_ex);
    patch::write(IAT_DirectDrawCreateEx, &create, sizeof create);
    patch::write(IAT_DirectDrawEnumerateExA, &enumerate, sizeof enumerate);
}

// LocoFixDraw answers (draw_layer.cpp's test helpers, the line of options.cpp).
bool draw_gateway_ours() { return g_decided && g_current == 0; }
// An outside layer answers - known only once decided (before that: false, wait_cursor.cpp keeps its looks).
bool draw_gateway_outside() { return g_decided && g_current != 0; }

// The launcher's Graphics list (options.cpp): {id, the name shown}, LocoFixDraw first; Windows' own only under Wine.
std::vector<std::pair<std::string, std::wstring>> draw_layer_list() {
    list_layers();
    std::vector<std::pair<std::string, std::wstring>> out;
    for (const Layer& l : g_layers) {
        if (l.id == BESIDE) out.push_back({l.id, launcher_text("draw_beside", L"DDraw.dll beside the game")});   // the pack chosen now
        else if (l.id == SYSTEM && under_wine()) out.push_back({l.id, launcher_text("draw_wine", L"Wine's own DirectDraw")});
        else if (l.id != SYSTEM) out.push_back({l.id, l.name});
    }
    return out;
}

// A dgVoodoo2 is among the layers the launcher lists (in draw\ or beside the exe): its Graphics list then leaves out the
// line that adds one (options.cpp).
bool draw_layer_has_dgvoodoo() {
    list_layers();
    for (const Layer& l : g_layers)
        if (l.dgvoodoo && l.id != SYSTEM) return true;
    return false;
}

// The launcher's dgVoodoo2 dialog (draw_voodoo.cpp) put a layer into draw\: the folders read again. A layer already
// loaded keeps its DLL (the dialog never replaces the files of a loaded one), and the layer in use stays in use.
void draw_layer_relist() {
    std::vector<Layer> old;
    old.swap(g_layers);
    const std::string current = old.empty() ? std::string() : old[g_current].id;
    g_listed = false;
    list_layers();
    for (Layer& l : g_layers)
        for (const Layer& o : old)
            if (o.id != OURS && o.create && _stricmp(o.id.c_str(), l.id.c_str()) == 0 && o.folder == l.folder) {
                l.loaded = true;
                l.create = o.create;
                l.enumerate = o.enumerate;
            }
    const int i = current.empty() ? -1 : find(current);
    g_current = i >= 0 ? static_cast<size_t>(i) : 0;
}

// The id the list shows as chosen: the layer in use, or before the first DirectDraw call the one saved.
std::string draw_layer_chosen() {
    if (g_decided) return g_layers[g_current].id;
    list_layers();
    return g_layers[static_cast<size_t>(chosen())].id;
}

// The launcher's OK, before the game makes its DirectDraw: the layer saved and made the one that answers.
void draw_layer_choose(const std::string& id) {
    list_layers();
    g_decided = true;
    const int i = find(id);
    save_choice(i >= 0 ? g_layers[i].id : OURS);
    if (i < 0 || static_cast<size_t>(i) == g_current) {
        if (i < 0) use(0);
        return;
    }
    patch::log("drawing layer: %s chosen in the launcher", g_layers[i].id.c_str());
    use(static_cast<size_t>(i));
}

// The layer in use for the log line at the first level load (options.cpp) and the problem report (report.cpp).
std::string draw_layer_in_use() {
    if (!g_decided) return "not decided yet";
    const Layer& l = g_layers[g_current];
    if (l.id == OURS) return "LocoFixDraw";
    if (l.id == SYSTEM) return under_wine() ? "Wine's own DirectDraw" : "Windows' own DirectDraw";
    return (l.id == BESIDE ? std::string("DDraw.dll beside the exe") : "draw\\" + l.id + "\\" + l.dll) + (l.dgvoodoo ? " (dgVoodoo2)" : "");
}
