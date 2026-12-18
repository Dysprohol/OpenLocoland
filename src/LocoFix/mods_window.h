// The launcher's window of the mods and the custom maps (mods_window.cpp), opened by the "..." button at the end of the
// Mods line or by a click on the line (mods.cpp). It only shows and opens folders: nothing is switched, moved or
// deleted in it. mods.cpp fills the rows, in the player's language; the reasons stay in logs\mods.txt's own words.
#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace mods_window {

enum class Tone { plain, off, warning, error };   // how a row is drawn: black, grey, dark yellow, red

struct Row {
    std::vector<std::wstring> cells;   // one for each column of its page
    std::wstring details;              // the box under the list, for the row picked (lines with \r\n)
    Tone tone = Tone::plain;
};

struct Page {
    std::wstring tab;                   // "Mods (4)"
    std::vector<std::wstring> columns;  // headers
    std::vector<int> widths;            // in dialog units, one for each column
    std::vector<Row> rows;
    std::wstring empty;                 // what the box says when there are no rows
    std::wstring pick;                  // ... and when no row is picked ("" - "Pick a row to see all about it here.")
};

struct Content {
    std::vector<Page> pages;   // Mods, Custom maps, and Zips when any was looked at this start
    int first = 0;             // the page opened first
    void (*write_log)() = nullptr;   // writes logs\mods.txt as things stand now (it is written as the game opens
                                     // objects.res, after the launcher: before, the file is the last start's)
};

// Modal over `owner` (the launcher).
void show(HWND owner, const Content& content);

}  // namespace mods_window
