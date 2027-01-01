#pragma once
#include <stdint.h>

#include "world.h"

namespace vp {

struct WardrobeGame {
    uint64_t outfit_of, outfits, kit_of, kits, kit_tag, set_of, sets, unlocks, item_of, vest_off, strip;
    uint32_t vest, ped_class;
};
void wardrobe_install(const WardrobeGame& game);

constexpr uint32_t kNoSet = ~0u;
uint64_t wardrobe_outfit(uint32_t item);
uint64_t wardrobe_kit(uint32_t item);
bool wardrobe_tagged(uint32_t item, uint32_t group, uint32_t tag);
uint32_t wardrobe_set_of(uint32_t person, uint32_t look);
uint64_t wardrobe_set(uint32_t set);
uint64_t wardrobe_unlocks();
uint64_t wardrobe_unlock(uint64_t table, uint32_t id);
uint64_t wardrobe_item(uint64_t list, uint64_t low, uint64_t high);

uint64_t wardrobe_vest_fn();
uint64_t wardrobe_strip_fn();
uint32_t wardrobe_vest();
bool wardrobe_vest_off(const WorldRef& ped);
bool wardrobe_strip(uint32_t set, bool put_back, const WorldRef* ped);

}
