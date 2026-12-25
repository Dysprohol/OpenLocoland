// The ground's picture in the editor (editor_ground.cpp): painting it with textures sampled from the
// campaign grounds, lowering it for water, and saving it as the map's own image.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The picture's height for a GRID level: the campaign grounds hold 1026 + 8 a unit (l06 and l13 at 0:
// 1025-1027, at 70: 1586, at 144: 2181); objects and water are drawn against these depths.
inline uint16_t picture_height(int level) { return static_cast<uint16_t>(1026 + 8 * level); }

// The GRIDs these functions take are the editor's: the map's rows and after them the rows past its last one (editor_edit.cpp
// "the rows past the GRID's last", ground of their own down to the frame and beyond), `gh` counting both; past the last
// row given the ground is that row's.
// The rows past a map's last row (`grid`: the map's own gw x gh; `rows` of them into `out`, rows x gw) a map without its
// own <map>.band gets: as its picture shows them - each cell's middle that a row of the picture shows takes the level
// shown there -, and a cell it shows nothing of (hidden behind higher ground, or under the picture's last row) the level
// of the nearest one shown above it in its column, the last GRID row's when none is. Of a picture (pw x ph, its top left
// corner at left, top; `height(px, py)` its height texel, < 0 none), or of the map's image (`image`, drawn centred on
// the ground object at x, y; the one in memory when it is that one): false when it could not be read.
// ground_band_unseen: those rows of a map whose picture shows none of them - each the last GRID row.
void ground_band_unseen(const short* grid, int gw, int gh, short* out, int rows);
void ground_band_given(const short* grid, int gw, int gh, int pw, int ph, float left, float top,
                       const std::function<int(int, int)>& height, short* out, int rows);
bool ground_band_given(const std::string& image, float x, float y, const short* grid, int gw, int gh, short* out, int rows);
// The GRID's ground (gw x gh with the rows past it) as a picture pw x ph with its top left corner at left, top shows it,
// walked as the relief walks it: f(px, py, y, z) for each pixel some ground reaches - its point y and level z.
void ground_seen(const short* grid, int gw, int gh, int pw, int ph, float left, float top,
                 const std::function<void(int px, int py, float y, float z)>& f);
struct PaintPatch;   // below
// ---- the ground from pictures (editor-ground.md "Import and export of the ground", changes.md 506) ----
// The colour picture of an import: the size of the map's picture (ground_picture_size), R5G6B5, with a PNG's alpha (empty:
// opaque). AS SEEN: its pixels are the picture's own (the export's AS SEEN); else (FROM ABOVE) the pixel px, py is the
// colour of the ground point at the map's x = px + left, y = py + top, seen from above and unlit.
struct GroundImportColour {
    bool as_seen = false;
    const std::vector<uint16_t>* pixels = nullptr;
    const std::vector<uint8_t>* alpha = nullptr;
};
// Inside a stroke (ground_stroke_begin), the GRID already the new one (`grid`, gw x gh: the editor's rows, the ones past
// the last too): the whole picture made anew - each pixel the ground point it shows (as the relief walks it), its colour
// the picture's (AS SEEN) or that point's lit by the slope (FROM ABOVE), its depth 1026 + 8 that point's level -, the land
// each point's unlit colour in the new GRID's layout, the textures painted none, the Water tool's bits cleared (their
// state before is in the stroke's patch: undo gives it back). `unreached`: pixels no ground reaches (the picture's
// colour, the depth of the nearest one reached in the column). False (and why) when the picture is not read or sizes
// differ.
bool ground_import(const short* grid, int gw, int gh, const GroundImportColour& colour, int& unreached, std::string& why);
// After that stroke's ground_stroke_end: its patch takes the import's state (nothing for another stroke).
void ground_import_patch(PaintPatch& p);
// The picture in memory: its size and where its top left corner is on the map; false when it is not read.
bool ground_picture_size(int& w, int& h, float& left, float& top);
// The colour picture of an export: the picture as it is (AS SEEN), or each ground point's own colour (FROM ABOVE: the
// land, read at the row where the GRID shows the point; without the land the picture's pixel there, its light taken
// out). `hidden`: FROM ABOVE's points no pixel shows now (hidden behind ground in front), given the land's colour there.
bool ground_export_colour(bool as_seen, const short* grid, int gw, int gh, std::vector<uint16_t>& out, int& hidden);

// The relief's light at a point of the GRID's ground (the sun's, or the earlier editor's from the upper left), and a
// colour lit by it (within 0.55-1.4, as the relief lights).
float ground_light_at(const short* grid, int gw, int gh, float x, float y, bool sun);
uint16_t ground_lit(uint16_t colour, float light);

// A stroke's rectangle of the picture before and after it (one step of the history).
struct PaintPatch {
    int x = 0, y = 0, w = 0, h = 0;
    std::vector<uint16_t> colour_before, height_before, colour_after, height_after;
    std::vector<uint8_t> texture_before, texture_after;   // the painted texture of each pixel (NO_TEXTURE: the original)
    std::vector<uint8_t> shaded_before, shaded_after;     // whether a baked shadow is in the pixel (ground_shadows)
    // the ground's own colours the stroke changed (editor_ground.cpp, "the land"): its squares of
    // LAND_TILE px, each before and after
    std::vector<int> land_tiles;
    std::vector<uint16_t> land_before, land_after;
    // the cells of the GRID whose light the picture shows that the stroke changed (a rectangle of cells)
    int shade_x = 0, shade_y = 0, shade_w = 0, shade_h = 0;
    std::vector<short> shade_before, shade_after;
    // an import of the ground (ground_import): what else it changed for the whole picture - the land's GRID and light, the
    // Water tool's bits - before and after; its bytes for the history's count
    std::shared_ptr<void> whole;
    size_t whole_bytes = 0;
};

constexpr uint8_t NO_TEXTURE = 255;

struct GroundTexture {
    std::string key, english;   // the player's own: no key, `english` its file's name (in the pack's code page),
                                // a mod's <id>:<file name>
    std::string mod;     // a mod's picture: the mod as the editor names it (mods.h ModFolder::title); empty otherwise
    uint16_t mean = 0;   // its average colour (R5G6B5), for the swatch
    bool available = false;
    bool own = false;    // a picture of the game folder's mods\textures\ or of a mod's textures\ (after the game's)
    bool meadow = false; // the meadow of File > New, drawn at each pixel (ground_meadow), not a sample
};

// File > New's meadow (editor_newmap.cpp) at a pixel of a map's picture: value noise with the one seed of
// every map, so the Paint tool's meadow is a new map's ground to the pixel.
uint16_t ground_meadow(int x, int y);

// Makes the held level's ground paintable: its picture read from the image of the map file `map`,
// drawn centred on the ground object at (x, y) with the live image `vid`. False (with the reason
// in `why`) when the image cannot be read, or - `no_memory` - when the picture and its copies do not
// fit in memory (then nothing of it is kept, and ground_prepare_failed() says so until the next
// level or ground_prepare). `grid` (gw x gh) is the GRID the picture shows now: the ground's own
// colours are kept for it (the relief draws moved ground from them).
bool ground_prepare(const std::string& map, float x, float y, void* vid, const short* grid, int gw, int gh, std::string& why,
                    bool& no_memory);
bool ground_prepare_failed();
bool ground_ready();
// The picture of the map file `map` is too big as a whole to be painted (map_area_band 2): its size
// in w, h. Read from the image's HEAD once a level.
bool ground_too_big(const std::string& map, int& w, int& h);
// The level goes: everything forgotten (and its memory given back).
void ground_reset();
// Run the level writes the map's copy and loads it, so the picture is read again from the copy: before
// the run, ground_keep keeps what the copy cannot tell - the original picture the right button or Shift
// restores, the textures painted on it, whether it was painted (nothing when the picture was not read) -
// moved out, not copied, and the rest of the picture freed for the run (the level goes next);
// back, once the picture is ready again, ground_take_kept puts that back (ground_kept: there is any).
void ground_keep();
bool ground_kept();
void ground_take_kept();
// The textures, read at the first use: the game's (game folder's editor\textures.tsv, sampled from the
// campaign grounds, and File > New's meadow after them), then the player's own pictures of mods\textures\ by name (PNG, BMP, JPEG, 8 to 1024
// px a side, at their own size, laid as ground_texture_lay says; a PNG's transparent pixels paint nothing,
// half transparent ones blend by their alpha), then those of each mod in use's textures\ folder, by name.
const std::vector<GroundTexture>& ground_textures();
// How many own pictures (mods\textures\ and the mods' textures\) were left out (unreadable, too small or big,
// too many; LocoFix.log says which and why, logs\mods.txt too for a mod's).
int ground_own_skipped();
// How the Paint tool lays a texture: turned by `turn` quarters clockwise (0-3: 0, 90, 180, 270 degrees),
// the turned picture repeated side by side (every copy the same way round) or mirrored (every other copy
// flipped, so a picture that does not tile meets itself without a seam), anchored to the map's picture.
// Each texture keeps its own while the game runs (never saved in the map, which keeps only the painted
// pixels): a game texture starts at 0 and mirrored, as the game's are laid, an own picture at 0 and side
// by side. The Water tool's bed and File > New's grounds always lay a texture its starting way. The meadow
// is drawn where it lies, neither turned nor repeated (its setting stays 0 and mirrored).
struct TextureLay {
    int turn = 0;
    bool mirrored = true;
};
TextureLay ground_texture_lay(int texture);
void ground_set_texture_lay(int texture, TextureLay lay);
// A texture's 128 x 128 sample (laid mirrored it tiles without seams); false when it is not available,
// is one of the player's own (their sizes vary) or the meadow (drawn, no sample).
bool ground_texture_sample(int texture, std::vector<uint16_t>& patch);

// A stroke: begin, any number of steps, end (the patch for the history, null when nothing changed).
void ground_stroke_begin();
// Paints a texture into a circle of the picture (screen coordinates of the map: x, y - z) - `strength`
// (0-1) of it a pass, the edge soft or hard; `restore` puts the original picture back there instead.
// With the GRID (gw x gh cells) the texture is lit by the slope of the ground each pixel shows, as the
// relief lights it.
void ground_paint(float x, float y, float radius, int texture, bool restore, float strength = 1, bool hard = false,
                  const short* grid = nullptr, int gw = 0, int gh = 0);
// The texture painted at a screen point of the map (its index; BED_TEXTURE + a kind for a bed's band),
// -1 where the picture is the original or a mix (an own picture's half transparent pixels). A picture
// saved before is recognized by its pixels: a texture laid at full strength is its sample at the
// pixel's place, in any of the eight ways it can be laid (ground_texture_lay; an own picture's opaque
// pixels only).
int ground_texture_at(float x, float y);
// The gravel bed's band under the track: the four kinds of the missions' bed decals (VID 612 meadow,
// 615 ice, 616 volcanic, 617 desert), the band's colours taken from the top of the decal itself
// (vid\<nvid>.vid, frame 1); a pixel of a band keeps BED_TEXTURE + its kind as its texture.
constexpr int BED_KINDS = 4;
constexpr uint8_t BED_TEXTURE = 200;
constexpr int BED_WIDTH = 28;   // px across: the missions' band (l10's painted one, l02's decals in play)
struct BedKind {
    int nvid;
    const char* key;
    const char* english;
    uint16_t mean = 0;   // R5G6B5, for the swatch and the pipette
    bool available = false;
};
const BedKind* ground_bed_kinds();
struct BedRail {   // a rail of the map (its object's place and direction)
    float x, y, z;
    int direction;
};
// Paints the band of a bed kind along the rails, `width` px across and centred on each rail's line
// (a quadratic curve through its two ends at the rail's height, a ramp's climbing with it); where
// two rails' bands meet a pixel takes the nearer line's. Only the first `paint` rails are painted; the
// others (rails beside them) only keep their own pixels, so a rail painted later meets its neighbour
// without a seam. `strength` and `hard` as ground_paint, `restore` puts the original picture back in
// the band instead - the original of the ground point each pixel shows now, relit for its slope (the GRID `grid`, gw x gh
// with the rows past its last; as Paint's right button), so a bed laid on ground moved since gives that ground back.
void ground_bed(const std::vector<BedRail>& rails, size_t paint, int kind, float width, float strength, bool hard,
                bool restore, const short* grid = nullptr, int gw = 0, int gh = 0);
// The distance of a screen point of the map (x, y - z) from a rail's line.
float ground_bed_distance(const BedRail& rail, float x, float y);
// A rail's line as ground_bed lays the band along it: up to `max` screen points of the map (x, y - z), the
// count written.
int ground_bed_path(const BedRail& rail, float* x, float* y, int max);
// The bed kind whose colour the picture has around a screen point (a band saved before), -1 when none.
int ground_bed_at(float x, float y);
// What the Water tool's right button or Shift gives back where the original picture is itself under a
// liquid - a map saved and loaded again (the picture read from its file is the one with the bed), a
// mission's own lake: dry land at `level` (a GRID level), its colours laid from a 128 x 128 window of the
// picture's own dry land with its top left at wx, wy (the stroke's start picture, mirrored as a texture
// is laid; wx < 0: the colours stay). `water` gives the highest liquid's level over a screen point of the
// map (-1: none), `top` the highest of all: a pixel whose original is not below the liquid there gets
// its original back, as before.
struct LandBack {
    std::function<int(float, float)> water;
    // a liquid's square (a screen point and the liquid's level there) whose ground before it is known: the Water tool laid
    // it in this session, or <map>.lakes told about it
    std::function<bool(float, float, int)> known;
    int top = -1;
    int level = 0;
    int wx = -1, wy = -1;
};
// The window of LandBack near the screen point x, y (within `reach` px): every 8th pixel of it dry (not
// below `water`'s level there) and, with `tolerance` >= 0, within that many levels of `level`; of those
// up to 192 px farther than the nearest, the most even of a colour near the nearest's. False: none.
bool ground_land_window(float x, float y, float reach, int level, int tolerance, const std::function<int(float, float)>& water,
                        int& wx, int& wy);
// Lowers the picture in a circle to `bed` (a GRID level) with a sloping shore, painting the bed
// with a texture (-1: none); `restore` puts the original heights and colours back - with `land`, the
// land it describes where the original is under the liquid.
// `skip`: screen points left alone (a square the stroke holds for another water: nothing changes there until replaced).
void ground_lower(float x, float y, float radius, int bed, int texture, bool restore, const LandBack* land = nullptr,
                  const std::function<bool(float, float)>& skip = nullptr);
// The frame's bottom on the screen (the map's last row, px): ground_lower paints no bed below it - no water lies there
// (the tiles end on the frame's line), and a lake drawn at the map's bottom left its bed bare under the line (the
// maintainer's picture, 2026-12-19). Set by the Water tool at each stroke; 0: no limit.
void ground_bed_bottom(float bottom);
// The Water tool's right button, after a dab gave the GRID cells back: a pixel whose original picture shows a cell that
// stands now at the level it shows there (`level(cx, cy)`: the cell's level, -1 off the GRID) gets its original depth
// whole - inside the brush's circle (x, y, radius), and near it where `given(cx, cy)` (the dab gave that cell back; its
// colour too). The picture and the GRID come back together. The pixels changed.
// water_only: only the pixels the Water tool lowered (or <map>.lakes gave back) - the eraser's stroke as a whole
// `soft` (the Water tool's eraser since 2026-12-17): Dab - the brush's weight of each pixel in the circle kept for the
// stroke (its highest), and the depth put back by it from where the stroke found it, never past the original; End - the
// same by the weights kept, over the whole stroke; pixels it never reached are left. Off: the original whole, inside the
// circle and on the cells `given` past it.
enum class EraseSoft { Off, Dab, End };
int ground_depth_follow_cells(float x, float y, float radius, const std::function<int(int, int)>& level,
                              const std::function<bool(int, int)>& given, bool water_only = false, EraseSoft soft = EraseSoft::Off);
// The eraser's weights: cleared at its stroke's start; a screen point's highest of the stroke so far (0 none, 1 full).
void ground_erase_weights_reset();
float ground_erase_weight_at(float x, float y);
// The picture's depth as the map was read (its original) at a screen point, -1 off the picture.
int ground_original_height_at(float x, float y);
// The GRID cell cx, cy given back as land at `level` by the Water tool during a stroke (where the original
// is under a liquid): the picture and the ground's own colours there are flat ground lit as such, and the
// relief lights it from there (the picture's light cell is part of the stroke's step).
void ground_shade_follow(int cx, int cy, int level);
std::shared_ptr<PaintPatch> ground_stroke_end();
// The last ground_stroke_end had no memory for the patch (it said so in the status line): the caller
// keeps no step of the history for the stroke. Asked once (the answer is taken).
bool ground_stroke_lost();
// A stroke whose ground_stroke_begin threw (out of memory): no longer under way, its copies freed.
void ground_stroke_drop();
// The ground import's highest address space in use (MB), marked at its stages (editor_edit.cpp; LocoFix.log): reset with
// true at its start, read with import_peak_mb.
void import_peak_mark(bool reset = false);
unsigned import_peak_mb();
// A stroke is under way (between ground_stroke_begin and ground_stroke_end).
bool ground_in_stroke();
// The picture's changes into the live image's textures: the brushes and the relief only note the
// rectangle they changed, and a frame writes it once (a texture locked once a frame, not once a dab).
void ground_flush();
// The relief (inside a stroke): the picture redrawn where the ground's heights went from `from` to
// `to` (GRID, gw x gh cells; the cells cx0..cx1, cy0..cy1 changed, having been between z_lo and z_hi
// in between) - the ground drawn where it now shows (raised ground higher on the screen, hiding
// what stands behind it), its texels taken from the stroke's start picture, shaded by the new slope
// against the old one, and its height texture raised or lowered with it (8 a level). `rows_lo` / `rows_hi` (gw
// each, or null): the first and last row changed in each column cx0..cx1 (none: lo > hi) - a column of the picture is
// then drawn only where its own columns' changed ground shows.
void ground_relief(const short* from, const short* to, int gw, int gh, int cx0, int cy0, int cx1, int cy1, int z_lo,
                   int z_hi, const int* rows_lo = nullptr, const int* rows_hi = nullptr);
// For the next ground_relief calls: the rows between the GRID's last row and the first row past it follow the cells (the
// editor's own ground) instead of carrying the picture's offset there (a mission's relief).
void ground_relief_border(bool follows);
// The picture is the map's own (not a campaign map's maps\lNN\lNN.vid as it came), or was changed.
bool ground_own();
// The image file of a map file's ground is a campaign map's own maps\lNN\lNN.vid.
bool campaign_ground_image(const std::string& image);
// Undo / redo of a stroke.
void ground_apply(const PaintPatch& patch, bool after);
// Objects' shadows baked into the picture (shadow_bake.h; editor-ground.md "Shadows baked into the ground"). Which
// objects are baked editor_edit.cpp says (editor_baked_objects: the marked ones of the level, not the deleted). A
// baked pixel is darkened as the engine's shadow darkens the ground, once however many shadows fall on it; the
// brushes keep it there, and every stroke's end shades the pixels it changed again from the baked objects and the
// depth as they are then. ground_shadows (inside a stroke): the pixels of the rectangle x0..x1, y0..y1 (the map's
// screen coordinates, as shadow_bake::box gives them with left = top = 0) shaded where a baked shadow falls now and
// unshaded where none does; how many changed. ground_shadows_known (once the picture is read, ground_prepare):
// which pixels of it have a baked shadow, from the marked objects - the picture read has them, so its original and
// the ground's own colours there are taken as the ground without them.
int ground_shadows(int x0, int y0, int x1, int y1);
// ground_shadows_add (inside a stroke): only `objects`' shadows added, each over its own box - the shadows of new
// objects when nothing else changed (placing, a scatter): the same pixels as ground_shadows, since a pixel is shaded
// when any baked shadow falls on it, without going over every baked object in a wide rectangle; how many changed.
int ground_shadows_add(const std::vector<uint8_t*>& objects);
void ground_shadows_known();
// Several steps' patches as one (the history's merge_steps, a step and its baked shadows): the rectangle of all of
// them, before as the earliest patch of a pixel had it, after as the picture is now; the land's squares and the light
// cells of the one patch that has them (a stroke's - the shadows' own have none).
std::shared_ptr<PaintPatch> ground_merge_patches(const std::vector<std::shared_ptr<PaintPatch>>& patches);
// The picture's height at a screen point of the map (0 outside).
int ground_level_at(float x, float y);
// Its height texel there as it is (1026 + 8 a level), -1 outside or when the picture is not read.
int ground_height_at(float x, float y);
// Test mode: the picture's height texels against the GRID (gw x gh) where the cells cx0..cx1, cy0..cy1
// show - each column walked front to back as the relief walks it, a pixel the ground point of those
// cells reaches compared with 1026 + 8 its level; the pixels more than 1.5 levels off (`worst`: the
// biggest difference in levels, at the screen point wx, wy). -1 when the picture is not read.
int ground_depth_check(const short* grid, int gw, int gh, int cx0, int cy0, int cx1, int cy1, int& pixels, float& worst,
                       int& wx, int& wy);
// The depth an older version's relief left standing over the ground: until 2026-11-20 ground a stroke
// uncovered kept the height texels of the ground that had hidden it, so a map saved then has places
// where its picture's depth is levels above the ground the picture shows there, and rails and objects
// on that ground are drawn behind it. The GRID's ground (gw x gh) walked as the relief walks it over
// the whole picture - the one in memory, else `image` read (centred on x, y): `seen` pixels, `agree`
// within 2 levels of the ground they show, `above` more than 2 levels over it. Decided by place, not
// for the whole map: a 128 px square of the picture whose pixels agree with their ground at 95 % or
// more (the editor's relief made it) gets its pixels over the ground put down to it (`squares`,
// `in_squares` px), one that agrees less (a picture's own relief, made by other means) is left as it
// is (`left` px in `left_squares`) - except under a rail: within a rail's footprint (`rails`: each a
// line of its two ends and middle at the line's level) a pixel more than half a level over the ground
// goes down to it (`under_rails` px; `rails_over` rails were hidden by it, more than about 4 levels over their line), a rail is never meant to be under the
// ground. Never below the surface of a liquid whose tile covers that point (`liquid`: the highest
// level over a screen point of the map, -1 none): such a pixel goes down to a level over it at most.
// With `fix` (the picture in memory only) the pixels change, noted for the stroke and the frame.
struct DepthRail {
    float x[3], y[3], level[3];   // end 0, the middle, end 1 and the line's level there
};
struct DepthRepair {
    int seen = 0, agree = 0, above = 0;
    int squares = 0, in_squares = 0, left_squares = 0, left = 0, rails_over = 0, under_rails = 0, by_liquid = 0;
    int put_under = 0, by_source = 0, doubtful = 0;   // REPAIR MAP's (`whole`): put up; left as its source's relief, or doubtful
    int by_changed_water = 0;   // the load's: left as the bed and banks of a water changed in the editor (`tiles`)
};
// What REPAIR MAP tells a picture's own relief by (ground_depth_source): the mission whose picture the map's ground came
// from - the map's image is that mission's, or the picture is its copy (its pixels the mission's where the editor did not
// change them) - with that picture's depth and that mission's GRID; none for a picture the editor made itself (a new map's
// meadow or plain ground: no relief of its own); `doubtful` when a mission's picture resembles it but too little to tell, or
// none could be read (`resemblance`: the share of compared pixels equal to the best mission's).
struct DepthSource {
    int mission = 0;
    bool doubtful = false;
    float resemblance = 0;
    std::vector<uint16_t> heights;   // the mission's picture's depth, w x h, its top left corner at left, top on the map
    int w = 0, h = 0;
    float left = 0, top = 0;
    std::vector<short> grid;   // the mission's GRID
    int gw = 0, gh = 0;
};
// `mission_map(n, grid, gw, gh, gx, gy)`: mission n's GRID and its ground object's place (editor_newmap.cpp
// campaign_map_ground). The pictures it compares are read once per map and picture size in a session.
DepthSource ground_depth_source(const std::function<bool(int, std::vector<short>&, int&, int&, float&, float&)>& mission_map);
// The one rule for a pixel off its ground, in two scopes. A load's (`whole` null): `grid` holds gh rows (the GRID's and the
// rows past it), `map_rows` of them the GRID's: weighed and put down against those alone, a pixel that shows the rows past
// them left (as before they were ground of their own), only pixels over their ground, in squares agreeing 95 % or under a
// rail, as above. REPAIR MAP's (`whole`, the picture in memory, every row of `grid`): every pixel more than DEPTH_AGREE
// levels off its ground - over (`in_squares`) or under it (`put_under`) - put to it, but a liquid's (in the square of a
// liquid's tile over that point: `by_liquid`, the rule Check the track counts by), one whose offset from
// its ground is the offset the source mission's picture has at the same ground point (`by_source`; another is put back to its ground with that offset), and every one when
// the source is doubtful or the mission's picture shows nothing at that point (`doubtful`). `rails` are the load's only.
// `tiles`: REPAIR MAP's the liquids' tiles (LiquidOwner); the load's the tiles of the waters changed in the editor only -
// a pixel in such a tile's square that is not buried is left (`by_changed_water`), unless a rail stands on it.
// A liquid's tile over a point of the screen: its drawn square (the map's x l..r, the screen's rows t..b: the tile's own
// place and the level it is drawn at, off the 128 grid where its water was moved) and the highest level its water reaches
// (its level; a mission's rising water the level it rises to). `LiquidTiles` gives every tile over the point (x, row).
struct LiquidTile {
    float l, t, r, b;
    int reach;
};
using LiquidTiles = std::function<void(float, float, std::vector<LiquidTile>&)>;
// Paint's liquids (ground_paint, a stroke's first dab): in the rows past the GRID's last and between them and it, a pixel
// whose height texel an older version left off is painted by the GRID's point - but not one a liquid owns, as REPAIR MAP
// judges it; none given, that rule is off.
void ground_paint_liquids(const LiquidTiles& tiles);
DepthRepair ground_depth_repair(const std::string& image, float x, float y, const short* grid, int gw, int gh, int map_rows,
                                const std::vector<DepthRail>& rails, const std::function<int(float, float)>& liquid, bool fix,
                                const DepthSource* whole = nullptr, const LiquidTiles& tiles = nullptr);
// Test mode (editor.cpp TEST_DAMAGE, tools/ground_fuzz.py "damage"): damage put into the picture's depth on purpose, as the
// faults REPAIR MAP is for look - `kind` "blob x y r dz" (the old wall bug's patch: the pixels within r of the screen
// point x, y dz levels deeper or higher), "streaks x0 x1 n dz" (n columns between x0 and x1 whose pixels showing the rows
// past the GRID's last `map_rows` are dz levels off: streaks under the last row), "pixels n seed dz" (n single pixels
// +-dz), "square x y dz" (the 128 px square of the picture at the screen point x, y dz levels off). Inside a stroke
// (ground_stroke_begin), so its step of the history holds it. The pixels changed; -1 when the picture is not read.
int ground_test_damage(const std::string& kind, const short* grid, int gw, int gh, int map_rows);
// The same for the rails alone, on the picture in memory, after the editor's own tools (a line laid, a stroke of the Ground
// height or Water tool): under each rail's footprint a pixel more than half a level over the ground seen there goes down to
// it (not below a liquid's surface), so no tool leaves a rail drawn behind the ground's picture. Only the columns of the
// rails are walked. `under_rails` and `rails_over` as above. Call it inside a stroke (ground_stroke_begin), so the step's
// patch of the history holds it.
DepthRepair ground_rails_put_down(const short* grid, int gw, int gh, const std::vector<DepthRail>& rails,
                                  const std::function<int(float, float)>& liquid);
// Check the track's count (`fix` false) and the Water tool's eraser (erase_depth_to_cells): the depth of every pixel the GRID's ground of the
// cells cx0..cx1, cy0..cy1 shows - with `radius` > 0 only the ground points whose screen place (x, y - z) lies within it of
// x, y - put to the ground seen there where it stands more than DEPTH_AGREE (2) levels over or under it. The depth is the
// ground's, so a liquid shows wherever the ground is under it and nowhere else (a pixel left standing over a lake's ground
// hid the liquid there for good; one under the ground showed it on dry land). The colours stay. Check the track's count
// keeps to what the editor and the game drew on purpose, which a picture alone cannot tell from a fault for sure (it still
// counts a mission ground's relief in squares that agree well: check_ground_depth; REPAIR MAP tells it by the mission's own
// picture, ground_depth_repair):
// - `liquid` (the highest liquid's level whose tile covers a screen point, -1 none): a pixel in a liquid's 128 px tile
//   square is left (`by_liquid`). The Water tool draws a lake's shore a pixel at a time and lowers the GRID a cell at a
//   time, so around every lake the two differ on purpose (a lava lake of one drag: 7,336 px over and 22,113 under, 3,432 of
//   them more than 16 levels - as far as a fault), all of it inside the lake's tile squares;
// - `square_agree` > 0: only the picture's 128 px squares whose seen pixels agree with their ground at least that share are
//   asked, as the load's repair (ground_depth_repair, at 0.95) weighs them (`by_square`). A mission's picture has relief of
//   its own the GRID does not hold (l01: 449,847 of 717,272 pixels seen stand off, l12: 2,816,366 of 3,020,800, nearly all in
//   squares agreeing under 50 %), and a map begun on one keeps it.
// `over` and `under` count the pixels found each way, `seen` the pixels looked at; with `fix`, inside a stroke
// (ground_stroke_begin), so the step's patch holds it.
struct DepthTruth {
    int seen = 0, over = 0, under = 0, by_liquid = 0, by_square = 0;
    int x = 0, y = 0;   // the screen point of the pixel found farthest off
    float worst = 0;
};
// Check the track's count (ground_depth_true over every row of `grid`, nothing fixed) at a load, before any tool has read
// the picture: from the image file `image` (its ground object at x, y) when the picture is not in memory, else from memory.
DepthTruth ground_depth_count(const std::string& image, float x, float y, const short* grid, int gw, int gh,
                              const std::function<int(float, float)>& liquid, float square_agree, const LiquidTiles& tiles = nullptr);
// `cell`, when given: only the pixels whose ground point lies in a GRID cell it says yes to (the cells a stroke gave back).
DepthTruth ground_depth_true(const short* grid, int gw, int gh, int cx0, int cy0, int cx1, int cy1, float x, float y, float radius,
                             bool fix, const std::function<int(float, float)>& liquid = nullptr, float square_agree = 0,
                             const std::function<bool(int, int)>& cell = nullptr, const LiquidTiles& tiles = nullptr);
// The picture's depth follows the cells under a stroke of the Water tool (both buttons), at its end: the cells are what the
// game stands objects and units on, so the picture goes to them, on a map saved before as on a new one. In the columns
// cx0..cx1 every pixel more than DEPTH_AGREE levels off the ground it shows (the GRID and the rows past it, as the relief
// draws it) that the stroke changed itself (`own`, by the pixel's index: ground_stroke_touched before the stroke's end) or
// whose ground lies on a cell it changed (`changed`) goes to that ground -
// but one under a liquid's tile (`liquid`: the highest level over a screen point, -1 none) whose water would show or
// hide by it (the water the author painted stays where it is: following the cells there would move the shore, up to
// 15,000 px of a lake a stroke in the test rig's random series), and on a campaign terrain's picture (`terrain`) one the
// stroke did not change in a 128 px square agreeing under 90 % with its ground (its own relief). A pixel raised outside
// every tile with a liquid's bed painted on it (`bed`) gets its ground's own colour back. Returns the pixels moved, `up`
// of them put up.
// Run after the stroke's tiles are settled (the eraser takes a dry square's tile at the stroke's end), as a stroke of its
// own (ground_stroke_begin) whose patch joins the step's. `gone` (a screen point in the 128 px square of a liquid's tile
// the stroke took away, at that tile's level) counts as the stroke's own too: an eraser stroke can leave the picture off
// its cells under a tile it keeps (the water shown there stays), and a later one that takes the tile changes nothing of
// those pixels itself (the test rig's random series, --relief seed 44: a sheet over a FLATTEN pit, saved and loaded,
// 8,764 px up to 110 levels over their cells in one square after the whole map was erased).
int ground_depth_follow_stroke(const short* grid, int gw, int gh, int cx0, int cx1, const std::function<bool(size_t)>& own,
                               const std::function<bool(int, int)>& changed, const std::function<int(float, float)>& liquid,
                               const std::function<bool(uint8_t)>& bed, bool terrain, int& up,
                               const std::function<bool(float, float)>& gone = nullptr,
                               const std::function<bool(float, float)>& gone_ground = nullptr);
// `gone_ground` (a ground point on the map, x and y, whose square a step of the waters left dry: water_left_dry) counts as
// the stroke's own too - judged on the map, not on the screen at a tile's level.
// The pixels the stroke under way changed the depth of (as it found them at ground_stroke_begin), empty with none under way.
std::vector<bool> ground_stroke_touched();
// The ground under the lakes, kept next to the map (editor_edit.cpp "the ground under the lakes, kept next to the map"):
// ground_hash - the picture as written by the next save (the one read while it is not painted), 0 when not ready;
// ground_frame - the picture's size and its top left corner on the map's screen; ground_lake_pixels - the pixels whose
// original (the ground before the Water tool and the other tools of this session) differs from the picture where
// `in_lake(px, py)`, with the original's depth and the colour the eraser gives back there (land_at_original); ground_lake_take - those originals put back after a load (and the land's colours
// there), and the land's GRID and light at the cells given (the levels before the lake). The pixels taken.
struct LakeGround {
    std::vector<uint32_t> index;    // the pixel (py * width + px)
    std::vector<uint16_t> height, colour;   // its original depth and colour
};
struct LakeCell {
    int cx, cy;
    short level;   // the cell's level before the Water tool lowered it
};
uint64_t ground_hash();
void ground_frame(int& w, int& h, float& left, float& top);
LakeGround ground_lake_pixels(const std::function<bool(int, int)>& in_lake);
int ground_lake_take(const LakeGround& g, const std::vector<LakeCell>& cells);
// Saving (editor.cpp save_map): whether the picture was painted and has to be written with the map;
// the image file it is written as for the map file `map` (a game path) - <map's folder>\<name>.vid,
// never a campaign ground's name; ground_write writes the picture into `file` a tile at a time (the
// temporary file of the save: editor.cpp puts it in place with the map). ground_write may throw
// std::bad_alloc; false when the file could not be written.
bool ground_save_needed();
std::string ground_save_image(const std::string& map);
bool ground_write(const std::string& file);

// The bound on a map's area (editor_newmap.cpp; DEVELOPERS.md "How big a map can be"): the band of
// w x h - 0 nothing to say, 1 a big map, 2 over the bound -, the bound itself, and whether a size is
// one the editor makes (File > New: `ow` = `oh` = 0) or resizes the map ow x oh to.
int map_area_band(int w, int h);
void map_area_limit(int& w, int& h);
bool map_size_allowed(int w, int h, int ow, int oh);
// The size of a ground image's picture from its HEAD (false when it is not a ground image).
bool ground_image_size(const std::string& image, int& w, int& h);
// Puts a map and its ground image, written whole as temporary files, in place as one step
// (editor_newmap.cpp; nothing replaced and the temporary files gone when it fails).
bool replace_map_files(const std::string& map_temp, const std::string& map, const std::string& image_temp, const std::string& image);

// The test build (LOCOFIX_SAVE_TEST, a define given to the compiler: never in a release) makes the
// n-th pass of a named place fail as an allocation does (LOCOFIX_FAIL, editor_newmap.cpp).
#if LOCOFIX_SAVE_TEST
void memory_test_point(const char* place);
#else
inline void memory_test_point(const char*) {}
#endif

// The clock for the editor's timings (ms, QueryPerformanceCounter).
double ground_clock();
// The time the strokes spent (ms) since the last reset: the relief's drawing, the writes into the
// live image's textures (and how many textures they locked), the brushes' pixels, the stroke's start (its copy of
// the picture); of a Paint stroke's dabs the pixels gone over (`laid`, their squares) and those whose colours were
// worked out (the rest were kept from an earlier dab); `reset` zeroes it.
struct GroundTimes {
    double relief = 0, upload = 0, paint = 0, begin = 0;
    int reliefs = 0, uploads = 0, locks = 0, paints = 0;
    long long laid = 0, worked = 0;
};
GroundTimes ground_times(bool reset);
