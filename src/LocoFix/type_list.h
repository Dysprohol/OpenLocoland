// A list of unit types longer than its cells (582): the cells show a page of it, turned by the palette's arrows (VID 475
// and 476), by the wheel while the pointer is over the cells, and a mark "1-18 OF 32" says which part is shown. Every
// such list - the editor's Vehicles palette, a factory's BUILD LIST, a held [+ CAR], a factory's list in play - shows
// the two alike (639): the mark in capitals with an arrow on either side of it, "<<< 1-18 OF 32 >>>", above the list at
// its right end (list_band). While the list fits, nothing of it is drawn: a panel without mods looks as before. The
// page is a view only: it is in no map, save or match; a click on a cell names the type, not the cell.
#pragma once
#include <algorithm>
#include <string>

#include "editor_text.h"

struct TypePages {
    int page = 0;

    static int count(int n, int per) { return per > 0 && n > per ? (n + per - 1) / per : 1; }
    void clamp(int n, int per) { page = (std::max)(0, (std::min)(page, count(n, per) - 1)); }
    int first(int per) const { return page * per; }
    bool previous(int n, int per) const { return count(n, per) > 1 && page > 0; }
    bool next(int n, int per) const { return page + 1 < count(n, per); }
    // by -1 / +1 (the wheel: towards the user, a page on); whether the page changed
    bool turn(int by, int n, int per) {
        const int was = page;
        page += by;
        clamp(n, per);
        return page != was;
    }
    // the place of a type in the list of a cell of the page, -1 past its end
    int at(int cell, int n, int per) const {
        const int i = first(per) + cell;
        return cell >= 0 && cell < per && i < n ? i : -1;
    }
};

// The language's text in capitals (the play's objectives font has no small letters, and the editor's rows are in
// capitals): a-z, and 0xe0-0xfe but 0xf7 - the small letters of code pages 1250 and 1251 alike, 0x20 under their capitals.
inline std::string capitals(std::string s) {
    for (char& ch : s) {
        const unsigned char u = static_cast<unsigned char>(ch);
        if ((u >= 'a' && u <= 'z') || (u >= 0xe0 && u <= 0xfe && u != 0xf7)) ch = static_cast<char>(u - 0x20);
    }
    return s;
}

// "1-18 OF 32": the first and the last type shown, counted from 1, and how many the list has (ListShown), in capitals
// in every place (639: the editor showed "1-18 of 32", the play "1-18 OF 32")
inline std::string type_list_mark(const TypePages& p, int n, int per) {
    const int first = p.first(per) + 1, last = (std::min)(n, p.first(per) + per);
    return capitals(ui_printf(ui_format("ListShown", "%d-%d of %d"), first, last, n));
}

// The band of a list's pages (639), the same in the four places: the arrow back, the mark, the arrow on, side by side,
// the whole ending at `right` - above the list, at its right end. The arrows' places are kept when there is no page
// that way, so the mark stays where it is as the pages turn. All in the place's own units, `scale` its interface's.
constexpr float LIST_ARROW_W = 63, LIST_ARROW_H = 22, LIST_BAND_GAP = 4;   // VIDs 475 / 476 at the normal size
struct ListBand {
    float previous = 0, next = 0;   // the arrows' middles
    float mark = 0;                 // the mark's left end
    float left = 0;                 // the band's left end (the previous arrow's)
};
inline ListBand list_band(float right, float mark_width, float scale = 1) {
    ListBand b;
    const float a = LIST_ARROW_W * scale, gap = LIST_BAND_GAP * scale;
    b.next = right - a / 2;
    b.mark = right - a - gap - mark_width;
    b.previous = b.mark - gap - a / 2;
    b.left = b.mark - gap - a;
    return b;
}
