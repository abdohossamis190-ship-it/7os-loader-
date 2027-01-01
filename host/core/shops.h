// Based on ViceHook (MIT). See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {

struct ShopsGame {
    uint64_t catalog, lock, take, release;
    bool (*readable)(uint64_t at, uint64_t bytes);
    bool (*writable)(uint64_t at, uint64_t bytes);
    void* (*room)(size_t bytes);
    void (*give)(void*);
};
void shops_install(const ShopsGame& game);
bool shops_known();
bool shops_ready();

constexpr int kMostShopItems = 512;
struct ShopItem { uint32_t item, category; };

int shops_items(uint32_t shop, ShopItem* out, int cap);
bool shops_add(uint64_t owner, uint32_t shop, ShopItem what);
bool shops_remove(uint64_t owner, uint32_t shop, ShopItem what);
int shops_forget(uint64_t owner);
int shops_add_all(uint64_t owner, ShopItem what);
int shops_remove_all(uint64_t owner, uint32_t item);
void shops_frame();

}
