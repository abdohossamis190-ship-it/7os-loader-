// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {

struct RadioGame {
    uint64_t manager;
    uint64_t alloc, make;
    uint64_t of_player, request;
};
void radio_install(const RadioGame& game);

const char* radio_add(uint32_t name, uint32_t label);
bool radio_remove(uint32_t name);
bool radio_picture(uint32_t name, uint64_t picture);
const char* radio_tune(uint32_t name, const void* who);
void radio_look();

}
