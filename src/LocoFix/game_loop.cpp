// The chains of game_loop.h: the GameWorld vtable's Run slot and the call of Graphics_DrawScene in GameWorld_Run.
#include "game_loop.h"

#include "patch.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace {

constexpr uintptr_t RUN_SLOT = 0x4756f4 + 3 * 4;      // GameWorld vtable slot 3
constexpr uintptr_t GAME_WORLD_RUN = 0x423550;
constexpr uintptr_t CALL_DRAW_SCENE = 0x423a0f;       // GameWorld_Run: call Graphics_DrawScene
constexpr uintptr_t DRAW_SCENE = 0x40f0c0;

struct Link { int rank; uintptr_t wrapper; uintptr_t* next; const char* who; };

struct Chain {
    const char* name;
    uintptr_t original;
    std::vector<Link> links;
    uintptr_t (*read)();              // what the slot or the call holds now
    void (*write)(uintptr_t target);  // makes it hold `target`

    uintptr_t head() const { return links.empty() ? original : links.front().wrapper; }

    bool add(int rank, void* wrapper, uintptr_t* next, const char* who) {
        const uintptr_t now = read();
        if (now != head()) {
            patch::log("%s: %s holds %08X, neither the game's %08X nor this chain's - not installed", who, name,
                       static_cast<unsigned>(now), static_cast<unsigned>(original));
            return false;
        }
        const Link link = {rank, reinterpret_cast<uintptr_t>(wrapper), next, who};
        links.insert(std::upper_bound(links.begin(), links.end(), link,
                                      [](const Link& a, const Link& b) { return a.rank < b.rank; }),
                     link);
        for (size_t i = 0; i < links.size(); ++i) *links[i].next = i + 1 < links.size() ? links[i + 1].wrapper : original;
        write(head());
        std::string order;
        for (const Link& l : links) order += std::string(l.who) + " -> ";
        char tail[16];
        std::snprintf(tail, sizeof tail, "%08X", static_cast<unsigned>(original));
        patch::log("%s: %s%s", name, order.c_str(), tail);
        return true;
    }
};

uintptr_t read_slot() { return *reinterpret_cast<const uintptr_t*>(RUN_SLOT); }
void write_slot(uintptr_t target) { patch::write(RUN_SLOT, &target, sizeof target); }

uintptr_t read_call() {
    const auto* code = reinterpret_cast<const uint8_t*>(CALL_DRAW_SCENE);
    if (code[0] != 0xE8) return 0;
    return CALL_DRAW_SCENE + 5 + *reinterpret_cast<const int32_t*>(code + 1);
}
void write_call(uintptr_t target) {
    patch::write_call(CALL_DRAW_SCENE, nullptr, 0, reinterpret_cast<void*>(target), 5);
}

Chain g_run = {"GameWorld_Run's vtable slot", GAME_WORLD_RUN, {}, &read_slot, &write_slot};
Chain g_scene = {"the call of Graphics_DrawScene at 0x423a0f", DRAW_SCENE, {}, &read_call, &write_call};

}  // namespace

bool game_run_hook(int rank, void* wrapper, uintptr_t* next, const char* who) {
    return g_run.add(rank, wrapper, next, who);
}

bool game_scene_hook(int rank, void* wrapper, uintptr_t* next, const char* who) {
    return g_scene.add(rank, wrapper, next, who);
}

bool game_loop_intact(std::string* why) {
    for (const Chain* c : {&g_run, &g_scene})
        if (c->read() != c->head()) {
            if (why) {
                char text[160];
                std::snprintf(text, sizeof text, "%s holds %08X, not %08X", c->name, static_cast<unsigned>(c->read()),
                              static_cast<unsigned>(c->head()));
                *why = text;
            }
            return false;
        }
    return true;
}
