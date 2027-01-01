// Based on ViceHook (MIT). See THIRD-PARTY.md.
#include "shops.h"

#include <string.h>

namespace vp {
namespace {

ShopsGame g_game;
constexpr uint32_t kRowsAt = 0x20, kCountAt = 0x28;
constexpr int kMostShops = 32, kMostRows = 4096;
struct Row {
    uint32_t shop, gap;
    ShopItem* items;
    uint16_t count, gap2[3];
};
static_assert(sizeof(Row) == 24, "las fichas van de 24 en 24");

struct Extra { uint64_t owner; uint32_t shop; ShopItem what; };
Extra g_extra[kMostShopItems];
int g_extra_count;
struct Changed {
    uint32_t shop;
    ShopItem *mine, *before, *game;
    uint16_t count, game_count;
};
Changed g_changed[kMostShops];
int g_changed_count;

class Locked {
public:
    Locked() { reinterpret_cast<void (*)(uint64_t)>(g_game.take)(g_game.lock); }
    ~Locked() { reinterpret_cast<void (*)(uint64_t)>(g_game.release)(g_game.lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
};

uint64_t address(const void* p) { return reinterpret_cast<uint64_t>(p); }
bool same(ShopItem a, ShopItem b) { return a.item == b.item && a.category == b.category; }
bool wanted(ShopItem has, ShopItem asked) { return has.item == asked.item && (!asked.category || has.category == asked.category); }

struct Table { Row* rows; int count; };
Table table() {
    const uint64_t catalog = *reinterpret_cast<const uint64_t*>(g_game.catalog);
    if (!catalog || !g_game.readable(catalog + kRowsAt, kCountAt + 2 - kRowsAt)) return {};
    Row* const rows = *reinterpret_cast<Row**>(catalog + kRowsAt);
    const int n = *reinterpret_cast<const uint16_t*>(catalog + kCountAt);
    return !rows || n > kMostRows || !g_game.readable(address(rows), n * sizeof(Row)) ? Table{} : Table{rows, n};
}
Row* row_of(uint32_t shop) {
    const Table all = shop ? table() : Table{};
    for (int i = 0; i < all.count; i++) {
        Row& row = all.rows[i];
        if (row.shop == shop) return !row.count || g_game.readable(address(row.items), row.count * sizeof(ShopItem)) ? &row : nullptr;
    }
    return nullptr;
}
Changed* changed_of(uint32_t shop) {
    for (int i = 0; i < g_changed_count; i++)
        if (g_changed[i].shop == shop) return g_changed + i;
    return nullptr;
}
bool has(const ShopItem* list, int n, ShopItem what) {
    for (int i = 0; i < n; i++)
        if (same(list[i], what)) return true;
    return false;
}
void put(Row* row, ShopItem* items, uint16_t count) { row->items = items, row->count = count; }
void drop(Changed* c) {
    g_game.give(c->before), g_game.give(c->mine);
    *c = g_changed[--g_changed_count], g_changed[g_changed_count] = {};
}

bool rebuild(uint32_t shop, Row* row) {
    Changed* c = changed_of(shop);
    const bool ours = c && row->items == c->mine;
    ShopItem* const game = ours ? c->game : row->items;
    const uint16_t game_count = ours ? c->game_count : row->count;
    int more = 0;
    for (int i = 0; i < g_extra_count; i++) more += g_extra[i].shop == shop;
    if (!more) {
        if (ours) put(row, game, game_count);
        if (c) drop(c);
        return true;
    }
    if (game_count + more > 0xFFFF || (!c && g_changed_count == kMostShops) || !g_game.writable(address(row), sizeof *row)) return false;
    ShopItem* const list = static_cast<ShopItem*>(g_game.room((game_count + more) * sizeof *list));
    if (!list) return false;
    if (game_count) memcpy(list, game, game_count * sizeof *list);
    int n = game_count;
    for (int i = 0; i < g_extra_count; i++)
        if (g_extra[i].shop == shop && !has(list, n, g_extra[i].what)) list[n++] = g_extra[i].what;
    if (!c) c = g_changed + g_changed_count++, *c = {};
    g_game.give(c->before);
    *c = {shop, list, c->mine, game, static_cast<uint16_t>(n), game_count};
    put(row, list, c->count);
    return true;
}

}

void shops_install(const ShopsGame& game) { g_game = game; }
bool shops_known() { return g_game.catalog && g_game.lock && g_game.take && g_game.release && g_game.readable && g_game.writable && g_game.room && g_game.give; }

bool shops_ready() {
    if (!shops_known()) return false;
    const Locked locked;
    return table().count > 0;
}

int shops_items(uint32_t shop, ShopItem* out, int cap) {
    if (!shops_known()) return -1;
    const Locked locked;
    const Row* const row = row_of(shop);
    if (!row) return -1;
    for (int i = 0; out && i < row->count && i < cap; i++) out[i] = row->items[i];
    return row->count;
}

bool shops_add(uint64_t owner, uint32_t shop, ShopItem what) {
    if (!shops_known() || !what.item || !what.category) return false;
    const Locked locked;
    Row* const row = row_of(shop);
    if (!row) return false;
    for (int i = 0; i < g_extra_count; i++)
        if (g_extra[i].owner == owner && g_extra[i].shop == shop && same(g_extra[i].what, what)) return has(row->items, row->count, what) || rebuild(shop, row);
    const Changed* const c = changed_of(shop);
    const bool ours = c && row->items == c->mine;
    if (has(ours ? c->game : row->items, ours ? c->game_count : row->count, what)) return true;
    if (g_extra_count == kMostShopItems) return false;
    g_extra[g_extra_count++] = {owner, shop, what};
    if (rebuild(shop, row)) return true;
    return g_extra_count--, false;
}

bool shops_remove(uint64_t owner, uint32_t shop, ShopItem what) {
    if (!shops_known() || !what.item) return false;
    const Locked locked;
    bool found = false;
    for (int i = g_extra_count; i-- > 0;)
        if (g_extra[i].owner == owner && g_extra[i].shop == shop && wanted(g_extra[i].what, what)) {
            memmove(g_extra + i, g_extra + i + 1, (--g_extra_count - i) * sizeof *g_extra);
            found = true;
        }
    Row* const row = found ? row_of(shop) : nullptr;
    if (row) rebuild(shop, row);
    return found;
}

int shops_add_all(uint64_t owner, ShopItem what) {
    if (!shops_known() || !what.item || !what.category) return 0;
    uint32_t shops[kMostShops];
    int n = 0, added = 0;
    {
        const Locked locked;
        const Table all = table();
        for (int i = 0; i < all.count && n < kMostShops; i++) {
            const Row* const row = row_of(all.rows[i].shop);
            for (int k = 0; row && k < row->count; k++)
                if (row->items[k].category == what.category) { shops[n++] = row->shop; break; }
        }
    }
    for (int i = 0; i < n; i++) added += shops_add(owner, shops[i], what);
    return added;
}

int shops_remove_all(uint64_t owner, uint32_t item) {
    int removed = 0;
    for (int i = g_extra_count; i-- > 0;)
        if (i < g_extra_count && g_extra[i].owner == owner && g_extra[i].what.item == item) removed += shops_remove(owner, g_extra[i].shop, {item, 0});
    return removed;
}

int shops_forget(uint64_t owner) {
    const int before = g_extra_count;
    for (int i = g_extra_count; i-- > 0;)
        if (i < g_extra_count && g_extra[i].owner == owner) shops_remove(owner, g_extra[i].shop, {g_extra[i].what.item, 0});
    return before - g_extra_count;
}

void shops_frame() {
    if (!g_changed_count || !shops_known()) return;
    const Locked locked;
    for (int i = g_changed_count; i-- > 0;) {
        Row* const row = row_of(g_changed[i].shop);
        if (row && row->items != g_changed[i].mine) rebuild(g_changed[i].shop, row);
    }
}

}
