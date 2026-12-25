// The ground from pictures and back (editor_ground_io.cpp; docs/dev/editor-ground.md "Import and export of the ground",
// changes.md 506; GitHub issue #16): File > Import ground... and Export ground..., and File > New's FROM PICTURES.
#pragma once
#include <windows.h>

#include <string>

// The Menu panel's GROUND PICTURES: 1 import, 2 export, 0 neither (a small box of two buttons).
int ground_pictures_choice(HWND owner);
// IMPORT GROUND: the dialog (a colour picture, a height picture, the view, the height's scale), then the import on the
// open map as one step of the history.
void ground_import_dialog(HWND owner);
// EXPORT GROUND: the dialog, then <name>_ground.png and <name>_height.png of the open map.
void ground_export_dialog(HWND owner);
// File > New's FROM PICTURES (editor_newmap.cpp): the same dialog for a new map - its size the colour picture's. True with
// the size when the map maker chose; the import is done once the new map is held (ground_import_after_load).
bool ground_import_new_dialog(HWND owner, int& w, int& h);
// editor_newmap.cpp: FROM PICTURES' map made (its path), or not (empty: the import waiting is dropped).
void ground_import_pending_map(const std::string& map);
// editor.cpp, a map held after its load: a new map's import waiting for it is done now (no step of the history).
void ground_import_after_load(const std::string& map);
// Test mode (editor.cpp's WM_COPYDATA): "<colour>|<height>|<above|seen>[|<grey at 0>|<grey a level>]" the import on the open
// map without the dialog ("-" for a value: the picture's own or the default), "new:<name>|..." the same as a new map;
// "<colour file>|<above|seen>" the export. The answers in LocoFix.log, as the dialogs' note lines and the status line.
bool ground_import_for_test(const std::string& text);
bool ground_export_for_test(const std::string& text);
