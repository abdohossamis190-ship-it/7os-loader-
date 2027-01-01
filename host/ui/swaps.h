// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace ui {

struct SwapGame {
    void* (*take)(size_t);
    bool (*writable)(uint64_t at, uint64_t size);
};
void swaps_install(const SwapGame& game);

using SwapMake = uint64_t (*)(uint64_t theirs, void* user);
constexpr int kTileSwaps = 32;
bool tile_swap(uint64_t key, SwapMake make, void* user);
void tile_restore(uint64_t key);
int tile_answers(uint64_t key);
void swaps_frame();

uint64_t texture_like(uint64_t theirs, const uint8_t* blocks, int w, int h);
void texture_drop(uint64_t ours);

}
}
