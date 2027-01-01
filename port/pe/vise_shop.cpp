// Based on VISE (MIT). See THIRD-PARTY.md.
#include <string.h>

#include "../../host/core/shops.h"
#include "gone.h"
#include "vicehook.h"
#include "vise_core.h"

#include "vise_tables.h"

namespace vp {
namespace pe {
namespace {

using Status = vise_status_t;
constexpr uint64_t kIsBlocked = 0x5244C93E0454924Aull;
constexpr int kOwners = 32;
struct Owner { uint64_t tag, from; };
Owner g_owners[kOwners];
int g_owner_count;

uint64_t ours(uint64_t tag) { return tag | 1ull << 63; }
bool remember(uint64_t tag, const void* from) {
    for (int i = 0; i < g_owner_count; i++)
        if (g_owners[i].tag == tag) return true;
    if (g_owner_count == kOwners) return false;
    return g_owners[g_owner_count++] = {tag, reinterpret_cast<uint64_t>(from)}, true;
}

VISE_CALL Status add_item(void*, uint64_t tag, const vise_shop_item_v1* item) {
    if (!item || item->size < sizeof *item || !item->item_hash) return VISE_ERR_INVALID_ARG;
    if (!tick_thread() || !shops_ready()) return VISE_ERR_UNAVAILABLE;
    if (!item->category_hash || item->filter_mask_match || item->price_override >= 0) return VISE_ERR_NOT_SUPPORTED;
    if (item->force_unlock && ask(kIsBlocked, item->item_hash)[0] & 0xff) return VISE_ERR_NOT_SUPPORTED;
    if (!remember(tag, __builtin_return_address(0))) return VISE_ERR_OUT_OF_MEMORY;
    return shops_add_all(ours(tag), {item->item_hash, item->category_hash}) ? VISE_OK : VISE_ERR_NOT_FOUND;
}
VISE_CALL Status remove_item(void*, uint64_t tag, uint32_t item) {
    if (!item) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    return shops_remove_all(ours(tag), item) ? VISE_OK : VISE_ERR_NOT_FOUND;
}
VISE_CALL uint32_t clear_owner(void*, uint64_t tag) { return tick_thread() ? static_cast<uint32_t>(shops_forget(ours(tag))) : 0; }
VISE_CALL int32_t is_available(void*) { return tick_thread() && shops_ready(); }
VISE_CALL uint32_t observed_count(void*) { return 0; }
VISE_CALL Status observed(void*, vise_shop_observed_collection_v1*, uint32_t, uint32_t*) { return VISE_ERR_NOT_SUPPORTED; }

int g_ctx;
const vise_shop_catalog_api_v1 kShop = {sizeof kShop, VISE_SHOP_CATALOG_API_VERSION, &g_ctx, add_item, remove_item, clear_owner, is_available, observed_count, observed};

}

const void* vise_shop_table() { return &kShop; }
void vise_shop_forget(const Gone& g) {
    for (int i = g_owner_count; i-- > 0;)
        if (g.holds(g_owners[i].from)) shops_forget(ours(g_owners[i].tag)), g_owners[i] = g_owners[--g_owner_count];
}

}
}
