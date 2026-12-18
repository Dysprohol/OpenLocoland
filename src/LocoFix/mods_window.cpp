// The launcher's window of the mods and the custom maps (mods_window.h). The maintainer's wish of 2026-12-10: the Mods
// line shows only "Gear platform and 2 more", and the whole list - with the custom maps alike - should open from the
// launcher too, not only on the menu's MODS page and the custom maps page in the game.
//
// One small window, modal over the launcher: a tab for each page (Mods, Custom maps, and Zips when the game looked at
// any as it started), a list of rows (comctl32's list view, one column for each fact), and under it a box with the
// row picked in full - for a mod not loaded the reason, as logs\mods.txt says it. Buttons open the mods folder, the
// maps folder and logs\mods.txt in Explorer and the player's text editor. Nothing is switched, moved or deleted here.
//
// The rows are drawn in the dialog's MS Sans Serif in its TrueType form, as the launcher's Graphics list (options.cpp):
// the bitmap font has the letters of code page 1252 only, and Russian came out as bars.
#include "mods_window.h"

#include "dialog_template.h"
#include "patch.h"

#include <commctrl.h>
#include <shellapi.h>

#include <string>

std::wstring launcher_text(const char* key, const wchar_t* fallback);   // language.cpp

namespace mods_window {
namespace {

constexpr int ID_TABS = 100, ID_LIST = 101, ID_DETAILS = 102, ID_OPEN_MODS = 103, ID_OPEN_MAPS = 104, ID_OPEN_LOG = 105;
constexpr short W = 340, H = 232;
constexpr short LIST_TOP = 7, LIST_H = 118, DETAILS_TOP = LIST_TOP + LIST_H + 4, DETAILS_H = 76, BUTTONS_TOP = H - 21;

struct Window {
    const Content* content = nullptr;
    int page = 0;
    HFONT font = nullptr;
};

RECT dialog_units(HWND dialog, int x, int y, int w, int h) {
    RECT r = {x, y, x + w, y + h};
    MapDialogRect(dialog, &r);
    return r;
}

bool load_classes() {
    static int loaded = -1;
    if (loaded >= 0) return loaded != 0;
    HMODULE comctl = LoadLibraryW(L"comctl32.dll");   // the game's exe does not load it (as update_check.cpp's hints)
    using Init = BOOL(WINAPI*)(const INITCOMMONCONTROLSEX*);
    const Init init = comctl ? reinterpret_cast<Init>(GetProcAddress(comctl, "InitCommonControlsEx")) : nullptr;
    const INITCOMMONCONTROLSEX classes = {sizeof classes, ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES};
    loaded = init && init(&classes) ? 1 : 0;
    if (!loaded) patch::log("mods window: comctl32 cannot be loaded - no list");
    return loaded != 0;
}

std::wstring game_path(const char* rel) {
    const std::string folder = patch::game_folder() + rel;
    const int n = MultiByteToWideChar(CP_ACP, 0, folder.c_str(), -1, nullptr, 0);
    std::wstring out(n > 0 ? static_cast<size_t>(n) : 1, L'\0');
    if (n > 0) MultiByteToWideChar(CP_ACP, 0, folder.c_str(), -1, out.data(), n);
    out.resize(wcslen(out.c_str()));
    return out;
}

void show_details(HWND dialog, const Window& w) {
    HWND list = GetDlgItem(dialog, ID_LIST);
    const Page& page = w.content->pages[w.page];
    const int picked = static_cast<int>(SendMessageW(list, LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_SELECTED));
    std::wstring text;
    if (page.rows.empty()) text = page.empty;
    else if (picked >= 0 && picked < static_cast<int>(page.rows.size())) text = page.rows[picked].details;
    else text = page.pick.empty() ? launcher_text("modlist_pick", L"Pick a row to see all about it here.") : page.pick;
    SetDlgItemTextW(dialog, ID_DETAILS, text.c_str());
}

void fill(HWND dialog, Window& w) {
    HWND list = GetDlgItem(dialog, ID_LIST);
    const Page& page = w.content->pages[w.page];
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(list, LVM_DELETEALLITEMS, 0, 0);
    while (SendMessageW(list, LVM_DELETECOLUMN, 0, 0)) {
    }
    for (size_t c = 0; c < page.columns.size(); ++c) {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.pszText = const_cast<wchar_t*>(page.columns[c].c_str());
        col.cx = dialog_units(dialog, 0, 0, c < page.widths.size() ? page.widths[c] : 60, 0).right;
        col.iSubItem = static_cast<int>(c);
        SendMessageW(list, LVM_INSERTCOLUMNW, c, reinterpret_cast<LPARAM>(&col));
    }
    for (size_t r = 0; r < page.rows.size(); ++r) {
        const Row& row = page.rows[r];
        LVITEMW item = {};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = static_cast<int>(r);
        item.lParam = static_cast<LPARAM>(r);
        item.pszText = const_cast<wchar_t*>(row.cells.empty() ? L"" : row.cells[0].c_str());
        const int at = static_cast<int>(SendMessageW(list, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&item)));
        for (size_t c = 1; c < row.cells.size(); ++c) {
            LVITEMW sub = {};
            sub.iSubItem = static_cast<int>(c);
            sub.pszText = const_cast<wchar_t*>(row.cells[c].c_str());
            SendMessageW(list, LVM_SETITEMTEXTW, at, reinterpret_cast<LPARAM>(&sub));
        }
    }
    // the last column takes the rest of the list's width
    if (!page.columns.empty()) SendMessageW(list, LVM_SETCOLUMNWIDTH, page.columns.size() - 1, LVSCW_AUTOSIZE_USEHEADER);
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, nullptr, TRUE);
    show_details(dialog, w);
}

void open(HWND dialog, const char* rel, bool folder) {
    const std::wstring path = game_path(rel);
    if (folder) CreateDirectoryW(path.c_str(), nullptr);   // no mods folder yet: an empty one to put mods in
    const INT_PTR done = reinterpret_cast<INT_PTR>(ShellExecuteW(dialog, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    patch::log("mods window: %s opened%s", rel, done > 32 ? "" : " - it failed");
    if (done <= 32)
        SetDlgItemTextW(dialog, ID_DETAILS, (launcher_text("modlist_cannot_open", L"Windows cannot open it:") + L" " + path).c_str());
}

INT_PTR CALLBACK window_proc(HWND dialog, UINT m, WPARAM wp, LPARAM lp) {
    Window* w = reinterpret_cast<Window*>(GetWindowLongPtrW(dialog, DWLP_USER));
    switch (m) {
    case WM_INITDIALOG: {
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        w = reinterpret_cast<Window*>(lp);
        SetWindowTextW(dialog, launcher_text("modlist_title", L"Mods and custom maps").c_str());
        const HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog, GWLP_HINSTANCE));
        const HFONT base = reinterpret_cast<HFONT>(SendMessageW(dialog, WM_GETFONT, 0, 0));
        LOGFONTW lf = {};
        GetObjectW(base, sizeof lf, &lf);
        lstrcpyW(lf.lfFaceName, L"Microsoft Sans Serif");
        w->font = CreateFontIndirectW(&lf);
        const WPARAM font = reinterpret_cast<WPARAM>(w->font ? w->font : base);
        RECT r = dialog_units(dialog, 7, LIST_TOP, W - 14, LIST_H);
        HWND tabs = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS, r.left, r.top, r.right - r.left,
                                    r.bottom - r.top, dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_TABS)), instance, nullptr);
        SendMessageW(tabs, WM_SETFONT, font, FALSE);
        for (size_t i = 0; i < w->content->pages.size(); ++i) {
            TCITEMW tab = {};
            tab.mask = TCIF_TEXT;
            tab.pszText = const_cast<wchar_t*>(w->content->pages[i].tab.c_str());
            SendMessageW(tabs, TCM_INSERTITEMW, i, reinterpret_cast<LPARAM>(&tab));
        }
        RECT inside = r;
        SendMessageW(tabs, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&inside));
        HWND list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
                                    inside.left, inside.top, inside.right - inside.left, inside.bottom - inside.top, dialog,
                                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LIST)), instance, nullptr);
        SendMessageW(list, WM_SETFONT, font, FALSE);
        SendMessageW(list, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);
        SetWindowPos(list, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        for (int id : {ID_DETAILS, ID_OPEN_MODS, ID_OPEN_MAPS, ID_OPEN_LOG, static_cast<int>(IDCANCEL)})
            SendDlgItemMessageW(dialog, id, WM_SETFONT, font, FALSE);
        SetDlgItemTextW(dialog, ID_OPEN_MODS, launcher_text("modlist_open_mods", L"Open the mods folder").c_str());
        SetDlgItemTextW(dialog, ID_OPEN_MAPS, launcher_text("modlist_open_maps", L"Open the maps folder").c_str());
        SetDlgItemTextW(dialog, ID_OPEN_LOG, launcher_text("modlist_open_log", L"Open logs\\mods.txt").c_str());
        SetDlgItemTextW(dialog, IDCANCEL, launcher_text("modlist_close", L"Close").c_str());
        w->page = w->content->first;
        SendMessageW(tabs, TCM_SETCURSEL, w->page, 0);
        fill(dialog, *w);
        patch::log("mods window: opened");
        return TRUE;
    }
    case WM_NOTIFY: {
        if (!w) return FALSE;
        const NMHDR* n = reinterpret_cast<const NMHDR*>(lp);
        if (n->idFrom == ID_TABS && n->code == TCN_SELCHANGE) {
            w->page = static_cast<int>(SendMessageW(n->hwndFrom, TCM_GETCURSEL, 0, 0));
            if (w->page < 0 || w->page >= static_cast<int>(w->content->pages.size())) w->page = 0;
            fill(dialog, *w);
            return TRUE;
        }
        if (n->idFrom == ID_LIST && n->code == LVN_ITEMCHANGED) {
            const NMLISTVIEW* v = reinterpret_cast<const NMLISTVIEW*>(lp);
            if (v->uChanged & LVIF_STATE) show_details(dialog, *w);
            return TRUE;
        }
        if (n->idFrom == ID_LIST && n->code == NM_CUSTOMDRAW) {   // the rows' colours
            NMLVCUSTOMDRAW* d = reinterpret_cast<NMLVCUSTOMDRAW*>(lp);
            LRESULT result = CDRF_DODEFAULT;
            if (d->nmcd.dwDrawStage == CDDS_PREPAINT) {
                result = CDRF_NOTIFYITEMDRAW;
            } else if (d->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                const Page& page = w->content->pages[w->page];
                const size_t r = static_cast<size_t>(d->nmcd.lItemlParam);
                if (r < page.rows.size()) {
                    switch (page.rows[r].tone) {
                    case Tone::off: d->clrText = GetSysColor(COLOR_GRAYTEXT); break;
                    case Tone::warning: d->clrText = RGB(0x90, 0x60, 0x00); break;
                    case Tone::error: d->clrText = RGB(0xc0, 0x00, 0x00); break;
                    default: break;
                    }
                }
            }
            SetWindowLongPtrW(dialog, DWLP_MSGRESULT, result);
            return TRUE;
        }
        return FALSE;
    }
    case WM_COMMAND:
        if (!w) return FALSE;
        switch (LOWORD(wp)) {
        case ID_OPEN_MODS: open(dialog, "mods", true); return TRUE;
        case ID_OPEN_MAPS: open(dialog, "maps", true); return TRUE;
        case ID_OPEN_LOG:
            if (w->content->write_log) w->content->write_log();   // this start's, not the last one's
            open(dialog, "logs\\mods.txt", false);
            return TRUE;
        case IDCANCEL:
        case IDOK: EndDialog(dialog, 0); return TRUE;
        default: return FALSE;
        }
    case WM_DESTROY:
        if (w && w->font) {
            DeleteObject(w->font);
            w->font = nullptr;
        }
        return FALSE;
    }
    return FALSE;
}

}  // namespace

void show(HWND owner, const Content& content) {
    if (content.pages.empty() || !load_classes()) return;
    using dialog::DialogTemplate;
    DialogTemplate t(L"Mods and custom maps", W, H);
    t.item(dialog::EDIT, L"", ID_DETAILS, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER, 7, DETAILS_TOP, W - 14,
           DETAILS_H);
    // the buttons as wide as the longest of the six languages need (Hungarian's "logs\mods.txt megnyitása" was cut at 80)
    t.item(dialog::BUTTON, L"", ID_OPEN_MODS, BS_PUSHBUTTON | WS_TABSTOP, 7, BUTTONS_TOP, 90, 14);
    t.item(dialog::BUTTON, L"", ID_OPEN_MAPS, BS_PUSHBUTTON | WS_TABSTOP, 100, BUTTONS_TOP, 90, 14);
    t.item(dialog::BUTTON, L"", ID_OPEN_LOG, BS_PUSHBUTTON | WS_TABSTOP, 193, BUTTONS_TOP, 86, 14);
    t.item(dialog::BUTTON, L"", IDCANCEL, BS_DEFPUSHBUTTON | WS_TABSTOP, W - 57, BUTTONS_TOP, 50, 14);
    Window w;
    w.content = &content;
    DialogBoxIndirectParamW(GetModuleHandleW(nullptr), t.get(), owner, window_proc, reinterpret_cast<LPARAM>(&w));
}

}  // namespace mods_window
