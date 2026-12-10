// The launcher's layout (the maintainer's choice of three trial layouts, 2026-12-01): a wider window,
// the picture on the left, the settings in a column on the right in three parts split by an etched
// line - the picture (full screen, resolution, graphics, FPS counter, frame limit), the game
// (language, cheat keys, all missions, the mods' box and line) and the updates (the check, at start, GitHub, test versions,
// the result line with its Download) - and Report a problem, Game folder, OK and Cancel in one row
// at the bottom. Before, the window was as narrow as the picture, with every row stacked under it.
//
// Only the places of the controls change: each stays the window its module made (language.cpp,
// frame_limit.cpp, options.cpp, mods.cpp, update_check.cpp, report.cpp), and the module still handles it and
// its setting. Those modules place their rows under the picture as they always did; this one moves
// them all once every module has placed its own and report.cpp its buttons (a posted message, posted
// again until the buttons are there), and again on a change of language, whose labels have other
// widths. The Tab key follows the reading order, and the template's fields that patch_exe.py moved out
// of the window (x -2000; they keep their state, the game reads them) no longer take it - it stopped
// on them unseen, and Space could tick "Don't show this dialog" there.
#include "patch.h"

#include <string>
#include <vector>

void update_rows_fit(HWND dialog);   // update_check.cpp
void mods_launcher_relabel(HWND dialog);   // mods.cpp

namespace {

constexpr uintptr_t IAT_DialogBoxParamA = 0x4751ac;
constexpr UINT WM_LAYOUT_PLACE = WM_APP + 45;   // posted at WM_INITDIALOG, after report.cpp's WM_APP + 44

// the controls of the modules (their own constants) and the template's
constexpr int ID_RESOLUTION = 1001, ID_FULL_SCREEN = 1005;
constexpr int ID_LANGUAGE = 1100, ID_LANGUAGE_LABEL = 1101;                          // language.cpp
constexpr int ID_COUNTER = 1110, ID_LIMIT_LABEL = 1111, ID_LIMIT = 1112;             // frame_limit.cpp
constexpr int ID_CHEATS = 1120, ID_UNLOCK = 1121, ID_GRAPHICS_LABEL = 1122, ID_GRAPHICS = 1123, ID_GRAPHICS_HELP = 1124;   // options.cpp
constexpr int ID_CHECK = 1130, ID_AT_START = 1131, ID_LINK = 1132, ID_STATUS = 1133, ID_GET = 1134,
              ID_PRERELEASES = 1135, ID_VERSION = 1136, ID_COPY = 1137, ID_AUTO_DOWNLOAD = 1138;// update_check.cpp
constexpr int ID_REPORT = 1140, ID_FOLDER = 1141;                                    // report.cpp
constexpr int ID_MODS = 1160, ID_MODS_STATUS = 1161, ID_MODS_LIST = 1162;           // mods.cpp
constexpr int ID_LINE_1 = 1150, ID_LINE_2 = 1151;                                    // ours: the lines
const int OFF_SCREEN[] = {1000, 1006, 1007, 1008, 1009, 1010, 1012};

// in dialog units: the template's margin and picture, the column right of it, the parts' heights
constexpr int MARGIN = 7, PICTURE_W = 171, PICTURE_H = 158;
constexpr int COLUMN_X = 186, COLUMN_W = 173, SPLIT = 80;   // SPLIT: where the column's second half starts
constexpr int PICTURE_ROWS = 40, GAME_ROWS = 40, UPDATE_ROWS = 92;

using DialogBoxParamA_t = INT_PTR(WINAPI*)(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM);
DialogBoxParamA_t g_dialog_box = nullptr;   // dpi_aware.cpp's hook, or report.cpp's
DLGPROC g_launcher_proc = nullptr;

HWND g_dialog = nullptr;   // the launcher once laid out
int g_tries = 0;

// Dialog units to pixels, as the template's controls are placed.
RECT units(HWND dialog, int x, int y, int w, int h) {
    RECT r = {x, y, x + w, y + h};
    MapDialogRect(dialog, &r);
    return r;
}

RECT rect_in(HWND dialog, HWND control) {
    RECT r;
    GetWindowRect(control, &r);
    MapWindowPoints(nullptr, dialog, reinterpret_cast<POINT*>(&r), 2);
    return r;
}

// A control at (x, y) in dialog units. `h` of a combo box is its open list's.
void put(HWND dialog, int id, int x, int y, int w, int h) {
    HWND control = GetDlgItem(dialog, id);
    if (!control) return;
    const RECT r = units(dialog, x, y, w, h);
    SetWindowPos(control, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

void align(HWND dialog, int id, DWORD how) {
    HWND label = GetDlgItem(dialog, id);
    if (!label) return;
    const LONG_PTR style = GetWindowLongPtrW(label, GWL_STYLE);
    SetWindowLongPtrW(label, GWL_STYLE, (style & ~static_cast<LONG_PTR>(SS_TYPEMASK)) | how);
    InvalidateRect(label, nullptr, TRUE);
}

// An etched line across the column (made once).
void line(HWND dialog, int id, int y) {
    if (!GetDlgItem(dialog, id))
        CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ, 0, 0, 10, 2, dialog,
                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                        reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog, GWLP_HINSTANCE)), nullptr);
    put(dialog, id, COLUMN_X, y, COLUMN_W, 1);
}

// ---- the three parts' rows, at (x, y), `w` wide; the second half from x + SPLIT ----

void picture_rows(HWND d, int x, int y, int w) {
    put(d, ID_FULL_SCREEN, x, y + 2, SPLIT - 3, 10);
    put(d, ID_RESOLUTION, x + SPLIT, y, w - SPLIT, 74);
    put(d, ID_GRAPHICS_LABEL, x, y + 17, SPLIT - 3, 8);
    put(d, ID_GRAPHICS, x + SPLIT, y + 14, w - SPLIT - 15, 60);
    put(d, ID_GRAPHICS_HELP, x + w - 13, y + 14, 13, 12);
    put(d, ID_COUNTER, x, y + 30, SPLIT - 16, 10);
    put(d, ID_LIMIT_LABEL, x + SPLIT - 14, y + 31, w - SPLIT - 30, 8);
    put(d, ID_LIMIT, x + w - 42, y + 28, 42, 110);
    align(d, ID_GRAPHICS_LABEL, SS_LEFT);
    align(d, ID_LIMIT_LABEL, SS_RIGHT);
}

void game_rows(HWND d, int x, int y, int w) {
    put(d, ID_LANGUAGE_LABEL, x, y + 3, SPLIT - 3, 8);
    put(d, ID_LANGUAGE, x + SPLIT, y, w - SPLIT, 80);
    put(d, ID_CHEATS, x, y + 16, SPLIT - 3, 10);
    put(d, ID_UNLOCK, x + SPLIT, y + 16, w - SPLIT, 10);
    put(d, ID_MODS, x, y + 30, 44, 10);   // the box, its line beside it: the mods in use
    put(d, ID_MODS_STATUS, x + 46, y + 31, w - 46 - 13, 8);   // then the "..." that opens the window of the mods
    put(d, ID_MODS_LIST, x + w - 12, y + 29, 12, 10);
    mods_launcher_relabel(d);   // the line's names measured again at its width here
    align(d, ID_LANGUAGE_LABEL, SS_LEFT);
}

// OpenLocoland's version and Copy; the check button and GitHub under them; the three boxes (at start,
// automatically, test versions) under those; the result line and Download under that (update_rows_fit
// then fits the button, the boxes and Copy to their labels)
void update_rows(HWND d, int x, int y, int w) {
    put(d, ID_VERSION, x, y + 2, w - 44, 9);
    put(d, ID_COPY, x + w - 40, y, 40, 12);
    y += 15;
    put(d, ID_CHECK, x, y, 86, 13);
    put(d, ID_LINK, x + w - 27, y + 3, 27, 9);
    put(d, ID_AT_START, x, y + 15, w, 10);
    put(d, ID_AUTO_DOWNLOAD, x, y + 27, w, 10);
    put(d, ID_PRERELEASES, x, y + 39, w, 10);
    put(d, ID_STATUS, x, y + 53, w, 24);
    put(d, ID_GET, x + w - 56, y + 52, 56, 13);
}

// ---- the buttons ----

int label_width(HWND control) {
    wchar_t text[256] = {};
    const int n = GetWindowTextW(control, text, 256);
    const HDC dc = GetDC(control);
    const HGDIOBJ old = SelectObject(dc, reinterpret_cast<HGDIOBJ>(SendMessageW(control, WM_GETFONT, 0, 0)));
    SIZE size = {};
    GetTextExtentPoint32W(dc, text, n, &size);
    SelectObject(dc, old);
    ReleaseDC(control, dc);
    return size.cx;
}

// Report a problem and Game folder at the left, OK and Cancel at the right, one row from `top` between
// `left` and `right` (pixels), each as wide as its label (OK and Cancel at least the template's 50
// units). Returns the row's bottom.
int place_buttons(HWND d, int left, int right, int top) {
    HWND report = GetDlgItem(d, ID_REPORT), folder = GetDlgItem(d, ID_FOLDER), ok = GetDlgItem(d, IDOK),
         cancel = GetDlgItem(d, IDCANCEL);
    const RECT o = rect_in(d, ok);
    const int h = o.bottom - o.top;
    const RECT gap = units(d, 0, 0, 4, 0), pad = units(d, 0, 0, 10, 0), least = units(d, 0, 0, 50, 0);
    auto width = [&](HWND b, int at_least) { return b ? max(at_least, label_width(b) + static_cast<int>(pad.right)) : 0; };
    auto at = [&](HWND b, int x, int w) {
        if (b) SetWindowPos(b, nullptr, x, top, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    };
    const int report_w = width(report, 0), folder_w = width(folder, 0);
    const int ok_w = width(ok, least.right), cancel_w = width(cancel, least.right);
    at(report, left, report_w);
    at(folder, left + report_w + (report ? gap.right : 0), folder_w);
    at(cancel, right - cancel_w, cancel_w);
    at(ok, right - cancel_w - gap.right - ok_w, ok_w);
    return top + h;
}

// ---- the window ----

HWND find_picture(HWND d) {
    for (HWND c = GetWindow(d, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        wchar_t type[16] = {};
        GetClassNameW(c, type, 16);
        if (lstrcmpiW(type, L"Static") == 0 && (GetWindowLongPtrW(c, GWL_STYLE) & SS_TYPEMASK) == SS_BITMAP) return c;
    }
    return nullptr;
}

// The client area `w` x `h` pixels; centred on its monitor the first time (the template's DS_CENTER),
// later the top-left corner stays.
void size_window(HWND d, int w, int h, bool centre) {
    RECT r = {0, 0, w, h};
    AdjustWindowRectEx(&r, static_cast<DWORD>(GetWindowLongPtrW(d, GWL_STYLE)), FALSE,
                       static_cast<DWORD>(GetWindowLongPtrW(d, GWL_EXSTYLE)));
    const int ww = r.right - r.left, wh = r.bottom - r.top;
    if (!centre) {
        SetWindowPos(d, nullptr, 0, 0, ww, wh, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }
    MONITORINFO m = {sizeof m};
    GetMonitorInfoW(MonitorFromWindow(d, MONITOR_DEFAULTTONEAREST), &m);
    const RECT& work = m.rcWork;
    const int x = work.left + max(0, static_cast<int>(work.right - work.left - ww) / 2);
    const int y = work.top + max(0, static_cast<int>(work.bottom - work.top - wh) / 2);
    SetWindowPos(d, nullptr, x, y, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
}

// The Tab key's order: the windows' order in the dialog.
void tab_order(HWND d, HWND picture) {
    static const int ORDER[] = {ID_FULL_SCREEN, ID_RESOLUTION, ID_GRAPHICS_LABEL, ID_GRAPHICS, ID_GRAPHICS_HELP, ID_COUNTER, ID_LIMIT_LABEL, ID_LIMIT,
                                ID_LINE_1, ID_LANGUAGE_LABEL, ID_LANGUAGE, ID_CHEATS, ID_UNLOCK, ID_MODS, ID_MODS_STATUS, ID_MODS_LIST, ID_LINE_2, ID_VERSION, ID_COPY, ID_CHECK, ID_LINK,
                                ID_AT_START, ID_AUTO_DOWNLOAD, ID_PRERELEASES, ID_STATUS, ID_GET, ID_REPORT, ID_FOLDER, IDOK, IDCANCEL};
    std::vector<HWND> order = {picture};
    for (int id : ORDER) order.push_back(GetDlgItem(d, id));
    for (int id : OFF_SCREEN) {
        HWND h = GetDlgItem(d, id);
        if (!h) continue;
        SetWindowLongPtrW(h, GWL_STYLE, GetWindowLongPtrW(h, GWL_STYLE) & ~static_cast<LONG_PTR>(WS_TABSTOP));
        order.push_back(h);
    }
    HWND previous = HWND_TOP;
    for (HWND h : order) {
        if (!h) continue;
        SetWindowPos(h, previous, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        previous = h;
    }
}

void lay_out(HWND d, bool first) {
    HWND picture = find_picture(d);
    if (picture) {   // where the template has it (by its window: its id is the template's -1)
        const RECT r = units(d, MARGIN, MARGIN, PICTURE_W, PICTURE_H);
        SetWindowPos(picture, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    int y = MARGIN;
    picture_rows(d, COLUMN_X, y, COLUMN_W);
    y += PICTURE_ROWS + 4;
    line(d, ID_LINE_1, y);
    y += 5;
    game_rows(d, COLUMN_X, y, COLUMN_W);
    y += GAME_ROWS + 4;
    line(d, ID_LINE_2, y);
    y += 5;
    update_rows(d, COLUMN_X, y, COLUMN_W);
    y += UPDATE_ROWS;
    const RECT row = units(d, MARGIN, max(y, MARGIN + PICTURE_H) + MARGIN, COLUMN_X + COLUMN_W - MARGIN, 0);
    const int bottom = place_buttons(d, row.left, row.right, row.top);
    tab_order(d, picture);
    update_rows_fit(d);   // the check button, its box and the result line fitted to their place
    const RECT end = units(d, COLUMN_X + COLUMN_W + MARGIN, MARGIN, 0, 0);
    size_window(d, end.left, bottom + end.top, first);
    InvalidateRect(d, nullptr, TRUE);
}

void relabel(HWND dialog) {
    if (dialog == g_dialog) lay_out(dialog, false);
}

INT_PTR CALLBACK launcher_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_LAYOUT_PLACE) {
        // report.cpp places its buttons at a message posted like this one: wait for them (a few turns at most)
        if (!GetDlgItem(dialog, ID_REPORT) && ++g_tries < 10) {
            PostMessageW(dialog, WM_LAYOUT_PLACE, 0, 0);
            return TRUE;
        }
        g_dialog = dialog;
        lay_out(dialog, true);
        return TRUE;
    }
    const INT_PTR result = g_launcher_proc(dialog, m, w, l);
    if (m == WM_INITDIALOG) {
        g_tries = 0;
        PostMessageW(dialog, WM_LAYOUT_PLACE, 0, 0);
    }
    if (m == WM_DESTROY) g_dialog = nullptr;
    return result;
}

INT_PTR WINAPI DialogBoxParamA_layout(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM param) {
    if (!IS_INTRESOURCE(name) && lstrcmpiA(name, "START_DIALOG") == 0) {
        g_launcher_proc = proc;
        proc = &launcher_proc;
    }
    return g_dialog_box(instance, name, parent, proc, param);
}

}  // namespace

void add_launcher_relabel(void (*relabel)(HWND dialog));   // language.cpp

// The last of the launcher's hooks (after report.cpp and dpi_aware.cpp): our proc is the nearest to the
// game's, so the other modules see every message first; our posted message waits for report.cpp's.
void install_launcher_layout() {
    g_dialog_box = *reinterpret_cast<DialogBoxParamA_t*>(IAT_DialogBoxParamA);
    void* dialog_box = reinterpret_cast<void*>(&DialogBoxParamA_layout);
    patch::write(IAT_DialogBoxParamA, &dialog_box, sizeof dialog_box);
    add_launcher_relabel(&relabel);
}
