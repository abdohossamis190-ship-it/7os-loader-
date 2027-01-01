#include "wardrobe.h"

#include <string.h>

#include "watch.h"

namespace vp {
namespace {

WardrobeGame g_game;
constexpr uint32_t kSetsCountAt = 4, kSetSize = 0x80, kSetListAt = 0x50, kSetTurnAt = 0x80;
constexpr uint32_t kUnlockRow = 16, kUnlockRowValue = 8, kMostUnlocks = 1u << 16;

template <class T> T at(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
template <class F> F* fn(uint64_t p) { return reinterpret_cast<F*>(p); }
bool pointer(uint64_t p) { return p >= 0x10000 && !(p >> 47); }

uint64_t ask(uint64_t function, uint64_t catalog_at, uint32_t item) {
    const uint64_t catalog = function && catalog_at && item ? at<uint64_t>(catalog_at) : 0;
    return pointer(catalog) ? fn<uint64_t(uint64_t, uint32_t)>(function)(catalog, item) : 0;
}
uint64_t original(uint64_t function) {
    const uint64_t before = function ? watch_original(function) : 0;
    return before ? before : function;
}

}

void wardrobe_install(const WardrobeGame& game) { g_game = game; }

uint64_t wardrobe_outfit(uint32_t item) { return ask(g_game.outfit_of, g_game.outfits, item); }
uint64_t wardrobe_kit(uint32_t item) { return ask(g_game.kit_of, g_game.kits, item); }
bool wardrobe_tagged(uint32_t item, uint32_t group, uint32_t tag) {
    return g_game.kit_tag && fn<uint8_t(uint32_t, uint32_t, uint32_t)>(g_game.kit_tag)(item, group, tag);
}

uint32_t wardrobe_set_of(uint32_t person, uint32_t look) {
    uint32_t set = kNoSet;
    if (g_game.set_of && person && look) fn<void(uint32_t*, uint32_t, uint32_t)>(g_game.set_of)(&set, person, look);
    return set;
}
uint64_t wardrobe_set(uint32_t set) {
    const uint32_t i = set & 0xFFFF;
    if (!g_game.sets || i >= at<uint32_t>(g_game.sets + kSetsCountAt)) return 0;
    const uint64_t one = g_game.sets + uint64_t{i} * kSetSize;
    return at<uint16_t>(one + kSetTurnAt) == set >> 16 ? one + kSetListAt : 0;
}

uint64_t wardrobe_unlocks() {
    const uint64_t table = g_game.unlocks ? at<uint64_t>(g_game.unlocks) : 0;
    return pointer(table) ? table : 0;
}
uint64_t wardrobe_unlock(uint64_t table, uint32_t id) {
    if (!id || !pointer(table) || table != wardrobe_unlocks()) return 0;
    const uint32_t room = at<uint32_t>(table), mask = room - 1;
    const uint64_t rows = at<uint64_t>(table + 8);
    if (!room || (room & mask) || room > kMostUnlocks || !at<uint32_t>(table + 4) || !pointer(rows)) return 0;
    for (uint32_t tries = 0, i = id & mask; tries < room; tries++, i = (i + 1) & mask) {
        const uint32_t name = at<uint32_t>(rows + uint64_t{i} * kUnlockRow);
        if (name == id) return at<uint64_t>(rows + uint64_t{i} * kUnlockRow + kUnlockRowValue);
        if (!name) return 0;
    }
    return 0;
}

uint64_t wardrobe_item(uint64_t list, uint64_t low, uint64_t high) {
    return g_game.item_of && pointer(list) && low && high ? fn<uint64_t(uint64_t, uint64_t, uint64_t)>(g_game.item_of)(list, low, high) : 0;
}

uint64_t wardrobe_vest_fn() { return g_game.vest ? g_game.vest_off : 0; }
uint64_t wardrobe_strip_fn() { return g_game.strip; }
uint32_t wardrobe_vest() { return g_game.vest; }
bool wardrobe_vest_off(const WorldRef& ped) {
    const uint64_t object = wardrobe_vest_fn() ? world_object(ped, g_game.ped_class) : 0;
    if (!object) return false;
    fn<void(uint64_t, uint32_t)>(original(g_game.vest_off))(object, g_game.vest);
    return true;
}
bool wardrobe_strip(uint32_t set, bool put_back, const WorldRef* ped) {
    const uint64_t object = ped && g_game.strip ? world_object(*ped, g_game.ped_class) : 0;
    if (!g_game.strip || (ped && !object) || !wardrobe_set(set)) return false;
    fn<void(uint32_t*, uint8_t, uint64_t)>(original(g_game.strip))(&set, put_back, object);
    return true;
}

}
