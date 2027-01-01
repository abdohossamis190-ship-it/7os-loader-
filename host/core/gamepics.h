// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {

struct GamePics {
    uint64_t items;
    uint64_t tile_find, tile_slots, tile_hold, tile_holder, tile_free;
    uint64_t screens;
};
void gamepics_install(const GamePics& game);
const GamePics& gamepics();

struct ItemRow { uint32_t item, group; };
uint32_t items_registered();
ItemRow item_registered(uint32_t n);

bool tile_known(uint64_t key);
uint32_t tile_hold(uint64_t key);
void tile_let_go(uint32_t held);
uint64_t* tile_slot(uint64_t key);

}
