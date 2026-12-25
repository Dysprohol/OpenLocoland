// How long a start takes and where it goes (changes.md 593): one line in LocoFix.log when the menu is first drawn and
// one when the editor is first ready - "start: N ms to the menu (mods M, merge G, icons I, palettes P, shadows H,
// key K, scripts S, engine E; ...)" - from the process's start, so a player's log says where the seconds of his start went.
#pragma once

namespace start_time {

enum Part {
    MODS,       // the zips taken in and the mods' folders read (mods_zips, before the merge)
    MERGE,      // the mods merged with the game's objects.res and the merged files written (mods.cpp merge, write_merged)
    ICONS,      // the state bar's icon atlases: planned and made again (plan_icons, write_icons)
    PALETTES,   // the editor palette's atlases at every interface size (write_icons)
    SHADOWS,    // the mods' pictures' shadows (make_shadows)
    KEY,        // the key of those made pictures: checked, or written after they were made (mods_key.h)
    SCRIPTS,    // the mods' scripts compiled with the game's template at a level's load (mods_scripts.cpp)
    LAUNCHER,   // the launcher open: the player's own time, not counted in the start
    OLD_GAME,   // a restarted game waiting for the old one to end (restart.cpp)
    PARTS
};

// Milliseconds since an arbitrary moment (QueryPerformanceCounter).
double now_ms();
// `ms` more (or less) of a part.
void add(Part part, double ms);

// A part's time from here to the end of the scope.
class Scope {
public:
    explicit Scope(Part part) : part_(part), from_(now_ms()) {}
    ~Scope() { add(part_, now_ms() - from_); }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    Part part_;
    double from_;
};

// frame_limit.cpp: a level loaded (the menu's map, or a level in editor mode), then every frame drawn.
void level_loaded(const char* map, bool editor);
void frame_drawn();

}  // namespace start_time
