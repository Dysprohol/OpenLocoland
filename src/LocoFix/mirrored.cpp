// An object drawn turned over left to right - the mirror image of its picture (the editor's mirror: a tree, a
// rock, a house with one picture only has no look that faces the other way; DEVELOPERS.md "Mirroring").
//
// The engine has no mirrored draw. A software sprite (SpriteVid, 16-bit: vtable 0x4755c8) is drawn from its
// frames' rows of runs, read anew at every draw: SpriteVid_Draw (0x450f10) takes the frame at
// this->data + this->frameOffsets[obj->frame] - the count n of its shadow's points and the n points (three
// shorts: x and y in the image, the height), the first row and the row count (shorts), then per row runs of a
// byte skip, a byte count and the count's pixels, a row ended by a zero short; a count of 0 with a skip is a
// longer gap (the draw's loops pass over it - for a sprite with heights since sprite_runs.cpp, BUGS.md F46: the
// original drew one stray pixel there). SpriteVid_DrawShadow (0x451df0), SpriteVid_DrawIntoTile
// (0x4520f0: a decal baked into the ground in play) and SpriteVid_MarkGroundHeight (0x44fb60) read the same
// frame the same way.
//
// So an object marked as mirrored is drawn by the engine's own code from a mirrored copy of its VID's frames:
// each row's runs in the other order, each run's pixels in the other order, the gaps the other way round, the
// shadow's points turned over and taken in the other order (the strip keeps its winding). The copy is made
// once a VID, when its first marked object is drawn; the four functions' slots in SpriteVid's vtable go
// through wrappers that put the copy's frame offsets into the VID for the time of the call - offsets counted
// from the VID's own data, so its palettes (the armies' colours, the scene's light) stay the ones in use.
// The image keeps its size and its place (the engine centres it on the object), so the mirror's axis is the
// object's own.
//
// The mark is a command of the object's own stack, saved with the map as frozen.cpp's hold is:
// {ACT_MIRRORED 171, 0, 0, MAGIC}. In the editor nothing updates the objects, the command stays where the save
// finds it. In play the engine would take it at the end of an animation's cycle, as any command of a stack, log
// an act it does not have and drop it - and it must not be put back after an update either, since
// Object_Update deletes an object whose death has played. So when a level is loaded to be played, every marked
// object goes into a list here (by its address, its VID and its time of creation, so another object made later
// at the same address is not taken for it) and its command out of its stack: the engine never sees it. A map
// is saved from the editor only, where the commands are in the stacks.
#include "mirrored.h"
#include "patch.h"
#include "shadow_bake.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <unordered_map>
#include <vector>

namespace {

constexpr uintptr_t SPRITE_VID_VTABLE = 0x4755c8;
constexpr uintptr_t SPRITE_VID_DRAW = 0x450f10, SPRITE_VID_SHADOW = 0x451df0, SPRITE_VID_INTO_TILE = 0x4520f0,
                    SPRITE_VID_MARK_HEIGHT = 0x44fb60;
constexpr size_t SLOT_DRAW = 0x0c, SLOT_SHADOW = 0x10, SLOT_INTO_TILE = 0x14, SLOT_MARK_HEIGHT = 0x20;
constexpr uintptr_t COMMAND_PUSH_BOTTOM = 0x438790;   // CommandList_PushBottom
constexpr uintptr_t OBJECT_MOVE_TO = 0x446640;

// GameObject, Vid, SpriteVid (re/types.txt)
constexpr size_t O_FRAME = 0x0c, O_CREATE_TIME = 0x18, O_VID = 0x1c, O_COMMANDS = 0x58;
constexpr size_t LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t W_LAYERS = 0x4c, W_LIST_SIZE = 0x10;
constexpr int LAYERS = 16;
constexpr size_t O_X = 0x30, O_Y = 0x34, O_Z = 0x38, O_LINK = 0x40;
constexpr size_t V_LINK_OFFSET_X = 0x4c, V_LINK = 0x5c;
constexpr size_t V_NVID = 0x04, V_IMAGE_FLAGS = 0x2a0, V_FRAME_COUNT = 0x2a4, V_IMAGE_WIDTH = 0x2a6, V_IMAGE_HEIGHT = 0x2a8;
constexpr size_t SV_FRAME_OFFSETS = 0x41c, SV_DATA_SIZE = 0x420, SV_DATA = 0x424;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

using Draw_t = void(__fastcall*)(uint8_t* vid, void* edx, uint8_t* obj);
using IntoTile_t = void(__fastcall*)(uint8_t* vid, void* edx, uint8_t* obj, void* tile, void* colour, void* second);
using PushBottom_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);
using MoveTo_t = void(__fastcall*)(void* o, void* edx, float x, float y, float z);

int mark_index(uint8_t* o) {
    const int count = at<int>(o + O_COMMANDS, LIST_COUNT);
    if (count <= 0) return -1;
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    if (!items) return -1;
    for (int i = 0; i < count; ++i)
        if (items[4 * i] == mirrored::ACT_MIRRORED && items[4 * i + 3] == mirrored::MAGIC) return i;
    return -1;
}

void take_mark(uint8_t* o) {
    for (int i = mark_index(o); i >= 0; i = mark_index(o)) {
        int& n = at<int>(o + O_COMMANDS, LIST_COUNT);
        int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
        std::copy(items + 4 * (i + 1), items + 4 * n, items + 4 * i);
        --n;
    }
}

void put_mark(uint8_t* o) {
    reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(o + O_COMMANDS, nullptr, mirrored::ACT_MIRRORED, 0, 0, mirrored::MAGIC);
}

// The marked objects of a level that is played (their commands are out of their stacks).
struct Played {
    uint8_t* vid;
    uint32_t created;
};
std::unordered_map<uint8_t*, Played> g_played;

bool marked(uint8_t* o) {
    if (mark_index(o) >= 0) return true;
    if (g_played.empty()) return false;
    const auto it = g_played.find(o);
    return it != g_played.end() && it->second.vid == at<uint8_t*>(o, O_VID) && it->second.created == at<uint32_t>(o, O_CREATE_TIME);
}

// The mirrored frames of a VID.
struct Twin {
    const uint8_t* data = nullptr;   // the VID's data and frames it was made of
    int size = 0, frames = 0;
    bool ok = false;
    std::vector<uint8_t> bytes;      // the mirrored frames, one after another
    std::vector<int> offsets;        // each one's offset counted from the VID's data (the engine adds it to that)
    std::vector<int> starts;         // and in `bytes`
};
std::map<uint8_t*, Twin> g_twins;

void put16(std::vector<uint8_t>& out, int v) {
    out.push_back(static_cast<uint8_t>(v & 0xff));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xff));
}
int get16(const uint8_t* p) {
    short v;
    std::memcpy(&v, p, 2);
    return v;
}

// One frame mirrored onto the end of `out`; false when it does not read as a frame of a picture `width` wide.
bool mirror_frame(const uint8_t* p, const uint8_t* end, int width, int height, int stride, std::vector<uint8_t>& out) {
    if (p + 2 > end) return false;
    const int n = get16(p);
    if (n < 0 || p + 2 + 6 * n + 4 > end) return false;
    put16(out, n);
    for (int k = n - 1; k >= 0; --k) {   // the shadow's points: turned over, in the other order
        const uint8_t* q = p + 2 + 6 * k;
        put16(out, width - get16(q));
        put16(out, get16(q + 2));
        put16(out, get16(q + 4));
    }
    p += 2 + 6 * n;
    const int top = get16(p), count = get16(p + 2);
    if (top < 0 || count < 0 || top + count > height + 1) return false;
    put16(out, top);
    put16(out, count);
    p += 4;
    struct Run {
        int col, length;
        const uint8_t* pixels;
    };
    std::vector<Run> runs;
    for (int row = 0; row < count; ++row) {
        runs.clear();
        for (int col = 0;;) {
            if (p + 2 > end) return false;
            const int skip = p[0], length = p[1];
            p += 2;
            if (!skip && !length) break;
            col += skip;
            if (p + static_cast<size_t>(length) * stride > end || col + length > width) return false;
            if (length) runs.push_back({col, length, p});
            p += static_cast<size_t>(length) * stride;
            col += length;
        }
        int at_col = 0;
        for (size_t k = runs.size(); k-- > 0;) {
            const Run& r = runs[k];
            int gap = width - (r.col + r.length) - at_col;
            if (gap < 0) return false;
            for (; gap > 255; gap -= 255) {   // a longer gap: skips without pixels, as the engine's own frames have them
                out.push_back(255);
                out.push_back(0);
            }
            out.push_back(static_cast<uint8_t>(gap));
            out.push_back(static_cast<uint8_t>(r.length));
            if (stride == 3) {   // the run's depth shorts, then its palette bytes
                for (int i = r.length - 1; i >= 0; --i) out.insert(out.end(), r.pixels + 2 * i, r.pixels + 2 * i + 2);
                for (int i = r.length - 1; i >= 0; --i) out.push_back(r.pixels[2 * r.length + i]);
            } else {
                for (int i = r.length - 1; i >= 0; --i) out.insert(out.end(), r.pixels + stride * i, r.pixels + stride * (i + 1));
            }
            at_col = width - r.col;
        }
        put16(out, 0);
    }
    return true;
}

// The bytes of a pixel by the image's flags, as SpriteVid_Draw's branches step over them: 2 | 1 | 8 (alpha
// palette) 1, 1 without 8 (16-bit colours) 2, 1 | 8 | 4 (a depth short and a palette byte) 3, 1 | 8  1; 0 when
// the draw draws nothing.
int pixel_stride(uint8_t* vid) {
    const uint16_t flags = at<uint16_t>(vid, V_IMAGE_FLAGS);
    if (!(flags & 1)) return 0;
    return (flags & 0xb) == 0xb ? 1 : !(flags & 8) ? 2 : (flags & 4) ? 3 : 1;
}

const Twin* twin_of(uint8_t* vid) {
    if (!vid || at<uintptr_t>(vid, 0) != SPRITE_VID_VTABLE) return nullptr;
    const uint8_t* data = at<uint8_t*>(vid, SV_DATA);
    const int size = at<int>(vid, SV_DATA_SIZE), frames = at<short>(vid, V_FRAME_COUNT);
    Twin& t = g_twins[vid];
    if (t.data == data && t.size == size && t.frames == frames) return t.ok ? &t : nullptr;
    t = Twin();
    t.data = data;
    t.size = size;
    t.frames = frames;
    const int* offsets = at<int*>(vid, SV_FRAME_OFFSETS);
    const int stride = pixel_stride(vid), width = at<short>(vid, V_IMAGE_WIDTH), height = at<short>(vid, V_IMAGE_HEIGHT);
    if (!data || !offsets || size <= 0 || frames <= 0 || !stride || width <= 0 || height <= 0) return nullptr;
    for (int f = 0; f < frames; ++f) {
        t.starts.push_back(static_cast<int>(t.bytes.size()));
        if (offsets[f] < 0 || offsets[f] >= size || !mirror_frame(data + offsets[f], data + size, width, height, stride, t.bytes)) {
            patch::log("mirrored: VID %d frame %d of %d does not read as a picture of %d x %d (%d bytes a pixel) - its objects are drawn as they are",
                       at<int>(vid, V_NVID), f, frames, width, height, stride);
            t.bytes.clear();
            return nullptr;
        }
    }
    put16(t.bytes, 0);   // an end to read up to
    for (int start : t.starts) t.offsets.push_back(static_cast<int>(t.bytes.data() + start - data));   // 32-bit: the engine's add wraps the same way
    t.ok = true;
    patch::log("mirrored: VID %d - %d frames of %d x %d turned over (%u bytes)", at<int>(vid, V_NVID), frames, width, height,
               static_cast<unsigned>(t.bytes.size()));
    return &t;
}

// The VID's frame offsets the mirrored ones while a marked object of it is drawn.
struct Turned {
    uint8_t* vid = nullptr;
    int* was = nullptr;
    Turned(uint8_t* v, uint8_t* o) {
        if (!o || !marked(o)) return;
        const Twin* t = twin_of(v);
        if (!t) return;
        vid = v;
        was = at<int*>(v, SV_FRAME_OFFSETS);
        at<int*>(v, SV_FRAME_OFFSETS) = const_cast<int*>(t->offsets.data());
    }
    ~Turned() {
        if (vid) at<int*>(vid, SV_FRAME_OFFSETS) = was;
    }
};

void __fastcall Draw_turned(uint8_t* vid, void* edx, uint8_t* obj) {
    const Turned turned(vid, obj);
    reinterpret_cast<Draw_t>(SPRITE_VID_DRAW)(vid, edx, obj);
}
void __fastcall Shadow_turned(uint8_t* vid, void* edx, uint8_t* obj) {
    if (shadow_bake::is(obj)) return;   // its shadow is in the ground's picture (shadow_bake.cpp)
    const Turned turned(vid, obj);
    reinterpret_cast<Draw_t>(SPRITE_VID_SHADOW)(vid, edx, obj);
}
void __fastcall IntoTile_turned(uint8_t* vid, void* edx, uint8_t* obj, void* tile, void* colour, void* second) {
    const Turned turned(vid, obj);
    reinterpret_cast<IntoTile_t>(SPRITE_VID_INTO_TILE)(vid, edx, obj, tile, colour, second);
}
void __fastcall MarkHeight_turned(uint8_t* vid, void* edx, uint8_t* obj) {
    const Turned turned(vid, obj);
    reinterpret_cast<Draw_t>(SPRITE_VID_MARK_HEIGHT)(vid, edx, obj);
}

bool g_installed = false;

// The object's linked child (the VID's link: a flag, a light, a smoke - Object_CreateLinked puts it at the VID's
// offset from the object) to the other side of an object drawn turned over, or back: where it stands at that
// offset to one side now and the other side is wanted.
void place_link(uint8_t* o, bool turned) {
    uint8_t* vid = at<uint8_t*>(o, O_VID);
    uint8_t* link = at<uint8_t*>(o, O_LINK);
    const float offset = vid ? at<float>(vid, V_LINK_OFFSET_X) : 0.0f;
    if (!link || offset == 0 || at<uint8_t*>(link, O_VID) != at<uint8_t*>(vid, V_LINK)) return;
    const float want = at<float>(o, O_X) + (turned ? -offset : offset), other = at<float>(o, O_X) + (turned ? offset : -offset);
    const float x = at<float>(link, O_X);
    if (x - other > 1.5f || other - x > 1.5f) return;   // not where the engine put it (or already on the wanted side)
    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(link, nullptr, want, at<float>(link, O_Y), at<float>(link, O_Z));
}

}  // namespace

namespace mirrored {

// (asked for every kind of object a mirror meets: the frames themselves are turned over when one is drawn)
bool can(uint8_t* vid) {
    if (!g_installed || !vid || at<uintptr_t>(vid, 0) != SPRITE_VID_VTABLE || !pixel_stride(vid)) return false;
    const auto known = g_twins.find(vid);
    if (known != g_twins.end() && known->second.data == at<uint8_t*>(vid, SV_DATA)) return known->second.ok;   // made, or found not to read
    return at<uint8_t*>(vid, SV_DATA) && at<int*>(vid, SV_FRAME_OFFSETS) && at<short>(vid, V_FRAME_COUNT) > 0 && at<short>(vid, V_IMAGE_WIDTH) > 0;
}

bool is(uint8_t* o) { return o && marked(o); }

void set(uint8_t* o, bool on) {
    if (!o) return;
    const bool was = marked(o);
    take_mark(o);
    g_played.erase(o);
    if (on && can(at<uint8_t*>(o, O_VID))) put_mark(o);
    if (marked(o) != was) place_link(o, !was);
}

const uint8_t* frame(uint8_t* o, const uint8_t** end) {
    uint8_t* vid = o ? at<uint8_t*>(o, O_VID) : nullptr;
    if (!vid || at<uintptr_t>(vid, 0) != SPRITE_VID_VTABLE) return nullptr;
    const int f = at<int>(o, O_FRAME), frames = at<short>(vid, V_FRAME_COUNT), size = at<int>(vid, SV_DATA_SIZE);
    const int* offsets = at<int*>(vid, SV_FRAME_OFFSETS);
    const uint8_t* data = at<uint8_t*>(vid, SV_DATA);
    if (!offsets || !data || f < 0 || f >= frames || size <= 0) return nullptr;
    if (g_installed && marked(o))
        if (const Twin* t = twin_of(vid)) {
            if (end) *end = t->bytes.data() + t->bytes.size();
            return t->bytes.data() + t->starts[static_cast<size_t>(f)];
        }
    if (offsets[f] < 0 || offsets[f] + 2 > size) return nullptr;
    if (end) *end = data + size;
    return data + offsets[f];
}

}  // namespace mirrored

void mirrored_level_loaded(void* w, bool held) {
    g_twins.clear();
    g_played.clear();
    if (!w || !g_installed) return;
    int count = 0;
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i) {
            uint8_t* o = items[i];
            if (!o || mark_index(o) < 0) continue;
            ++count;
            place_link(o, true);   // the level's loading put it at the VID's own offset
            if (held) continue;
            g_played[o] = {at<uint8_t*>(o, O_VID), at<uint32_t>(o, O_CREATE_TIME)};
            take_mark(o);
        }
    }
    if (count) patch::log("mirrored: %d objects of the map are drawn turned over%s", count, held ? "" : " (their marks kept out of the engine's way while it plays)");
}

uintptr_t mirrored_draw_function() { return reinterpret_cast<uintptr_t>(&Draw_turned); }

void install_mirrored() {
    struct Slot {
        size_t slot;
        uintptr_t function;
        void* wrapper;
    };
    const Slot slots[] = {{SLOT_DRAW, SPRITE_VID_DRAW, reinterpret_cast<void*>(&Draw_turned)},
                          {SLOT_SHADOW, SPRITE_VID_SHADOW, reinterpret_cast<void*>(&Shadow_turned)},
                          {SLOT_INTO_TILE, SPRITE_VID_INTO_TILE, reinterpret_cast<void*>(&IntoTile_turned)},
                          {SLOT_MARK_HEIGHT, SPRITE_VID_MARK_HEIGHT, reinterpret_cast<void*>(&MarkHeight_turned)}};
    for (const Slot& s : slots)
        if (!patch::check(SPRITE_VID_VTABLE + s.slot, &s.function, sizeof s.function)) {
            patch::log("mirrored: SpriteVid's vtable is not the expected one (slot 0x%x) - mirrored objects are drawn as they are",
                       static_cast<unsigned>(s.slot));
            return;
        }
    for (const Slot& s : slots) patch::write(SPRITE_VID_VTABLE + s.slot, &s.wrapper, sizeof s.wrapper);
    g_installed = true;
}
