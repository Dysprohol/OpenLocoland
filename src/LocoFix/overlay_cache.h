// The editor's overlay's pixels kept from one frame to the next (overlay_cache.cpp; changes.md 482, docs/dev/editor-ui.md
// "The overlay's pixels kept from frame to frame").
//
// soft_overlay::Overlay draws a batch of software pictures - those put on the picture at once - twice into memory of
// ours and reads the two passes for what was drawn (fix 61): for a panel's big pictures most of a frame. The cache keeps
// each batch of a frame with its calls and what they made - the pixels' box and the blocks' mask ready to put, the
// depths they wrote, how far they moved the drawing's random numbers - and when the next frame's batch makes the same
// calls (every input compared, nothing assumed), they are not drawn: the kept pixels go up through the same Blts.
#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include <windows.h>

struct IDirectDrawSurface7;

namespace soft_overlay {

// A picture of a batch as Graphics_DrawVid draws it: each input of its pixels that can differ from one call to the
// next. What the VID is made of and the light are checked once a batch (Cache::Scene, the content function).
// Compared as bytes: four-byte fields, no padding.
struct Call {
    const uint8_t* vid;
    int frame;
    float x, y, z;
    uint32_t vid_flags;          // as drawn (draw_screen_vid shows a hidden tile for its call)
    int army;                    // army_colours.cpp's draw_vid_army (-1: the VID's own)
    uint32_t darken, brighten;   // ... and its draw_vid_shift
    float camera_x, camera_y;    // the stand-in is made at x + camera and drawn at its place - camera
    int clip[4];                 // g_drawClipLeft, Top, Right, Bottom
};
static_assert(sizeof(Call) == 15 * 4, "a Call is compared as bytes");

// What a batch's pixels are put on the picture with (Overlay::put_kept).
struct Put {
    RECT drawn = {};    // the pixels' box (right and bottom exclusive)
    RECT area = {};     // the 2 x 2 blocks' area: the box and one pixel up and left of it
    uint16_t key = 0;   // the box's colour key
    IDirectDrawSurface7* box = nullptr;    // the pixels, the key elsewhere (system memory)
    IDirectDrawSurface7* mask = nullptr;   // the blocks' mask, two rounds one above the other (fix 106)
};

// What a VID's pixels are made of, as a number (editor_edit.cpp): frame -1 its own part (palettes, armyGamma, where its
// frames are), a frame's number the bytes of that frame.
using VidContent = uint64_t (*)(const uint8_t* vid, int frame);

class Cache {
public:
    // Per batch, at its end: what all its calls share.
    struct Scene {
        uint32_t light[2];      // Graphics' gamma, the map's light (a picture with a colour shift takes it)
        uint32_t world_flags;   // World.flags 0x21 (the editor's mode, a level loading: Object_Construct's way)
    };

    Cache() = default;
    ~Cache();
    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;

    // Test mode: LOCOFIX_TEST_OVERLAY_CACHE=0 draws every batch, as before (read once, at the first call); =check keeps
    // and puts as usual but also draws every hit's batch as before and compares (checking, check_hit); =full and
    // =full-check do the same in full screen too, where the cache is otherwise off (full_screen_too).
    static bool enabled();
    static bool checking();
    static bool full_screen_too();

    // The depth a batch is drawn against, w x h, every value 0 but where the batch drew; nullptr: none.
    uint16_t* own_depth(int w, int h);

    // A call of the batch, as it comes: `keepable` - its drawing does nothing but its pixels; `depth` - the depth it
    // tests and writes; `random` - the drawing's random state before it. True: the batch so far is the start of a
    // kept one - the call is not drawn now.
    bool offer(const Call& c, bool keepable, int depth, uint32_t random);
    // The calls of the batch not drawn yet (all of them up to `end`): draw them, then drawn(end).
    const std::vector<Call>& calls() const { return calls_; }
    size_t drawn_count() const { return drawn_; }
    void drawn(size_t end) { drawn_ = end; }
    bool open() const { return open_; }

    // At the batch's end, before drawing anything more: the kept batch whose pixels are this batch's, or nullptr. Its
    // calls matched, its VIDs and scene are the same, its surfaces are there, and the scene's depth under its pixels
    // is not above its pictures' (`depth`, `pitch` in pixels: the depth buffer, locked).
    const Put* hit(const Scene& scene, VidContent content, const uint16_t* depth, int pitch);
    // After its pixels were put: the depths it wrote into the depth buffer, the random numbers moved as drawing moved them.
    void hit_put(uint16_t* depth, int pitch);
    // The test's check of the hit just found, its batch drawn again against own_depth and collected: `pixels` whether the
    // overlay's pixels were the kept ones; here the depths drawn and the random steps (from `random_before` to the state
    // now). Logs a difference, and the count every 500 hits. own_depth is filled again over the box.
    void check_hit(bool pixels, const RECT& drawn, uint32_t random_before, const char* pixel_note);

    // A batch drawn against own_depth: true when the scene's depth under its pixels (`drawn`, the passes' box) is not
    // above its pictures', so they are the engine's pixels - the depths it wrote then go into the depth buffer.
    bool drawn_fits(const RECT& drawn, const uint16_t* depth, int pitch) const;
    // For the log of a batch that does not fit: how many of its pixels have the scene in front, and the first of them
    // (its place, the scene's depth there and the batch's lowest picture's depth).
    int in_front(const RECT& drawn, const uint16_t* depth, int pitch, int& x, int& y, int& scene, int& batch) const;
    void write_depths(const RECT& drawn, uint16_t* depth, int pitch) const;
    // Whether this batch is to be kept - before the overlay hands its surfaces: each call keepable, the memory there,
    // and the same calls drawn before (seen_): a batch that changes every frame is never kept, so it does not take the
    // overlay's surfaces each frame for nothing.
    bool keepable();
    // Keeps the batch drawn (its surfaces now the cache's); `random` the drawing's state after it.
    void keep(const Put& put, const Scene& scene, VidContent content, uint32_t random);
    // The batch's end: own_depth filled again over `drawn` (empty: nothing drawn).
    void close(const RECT& drawn);

    // The overlay's part of a frame (soft::Window): the kept batches not met in it are let go at its end.
    void part_ends();
    // Everything let go (the overlay's size changed, the editor left); `why` for the log.
    void release(const char* why);

    size_t bytes() const { return bytes_; }

private:
    struct Batch {
        std::vector<Call> calls;
        struct Made {   // a VID (frame -1) or a frame of it drawn, and its content
            const uint8_t* vid;
            int frame;
            uint64_t content;
        };
        std::vector<Made> made;
        Scene scene;
        int depth = 0;                 // its pictures' lowest depth
        std::vector<uint16_t> depths;  // over the drawn box, row by row: what it wrote, 0 where it drew nothing
        Put put;
        int random_steps = 0;
        size_t bytes = 0;
        bool met = false;              // met in the overlay's part now
        ~Batch();
    };
    void free_batch(size_t i);

    std::vector<std::unique_ptr<Batch>> kept_;
    size_t bytes_ = 0, most_ = 0;
    bool used_ = false;   // a batch was drawn in the overlay's part now

    // the batch being drawn
    std::vector<Call> calls_;
    std::vector<size_t> candidates_;   // kept_ whose calls start as calls_
    size_t drawn_ = 0;
    size_t hit_ = 0;
    bool open_ = false, matching_ = false, keepable_ = true;
    int depth_ = 0;
    uint32_t random_ = 0;
    uint64_t hash_ = 0;   // of calls_ (FNV-1a), for seen_

    static constexpr int SEEN = 256;
    uint64_t seen_[SEEN] = {};   // the last batches drawn and not kept: their calls' hashes
    int seen_next_ = 0;

    unsigned checked_ = 0, wrong_ = 0;   // the test's check
    std::vector<uint16_t> own_;
    int w_ = 0, h_ = 0;
};

}  // namespace soft_overlay
