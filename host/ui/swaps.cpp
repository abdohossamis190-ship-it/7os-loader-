// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#include "swaps.h"

#include <string.h>

#include "../core/gamepics.h"
#include "texobj.h"

namespace vp {
namespace ui {
namespace {

constexpr size_t kPage = 4096, kObject = 0x100, kView = 0x28, kViewAt = 0x60, kUses = 0x46;
constexpr uint16_t kOurUses = 0x4000;
constexpr uint32_t kTile = 64, kMostSide = 8192, kRestFrames = 10, kAskAgain = 60;
constexpr uint32_t kFormatMask = 0x1ff, kLooks = 0xfff, kSmoothing = 0xffff0;

SwapGame g_game;
uint32_t g_frame;

struct Tile {
    uint64_t key;
    SwapMake make;
    void* user;
    uint64_t theirs, ours;
    uint32_t held, wait, leave;
    int answers;
    bool again;
};
Tile g_tiles[kTileSwaps];
struct Made { uint64_t object; uint32_t w, h, dropped; } g_made[4 * kTileSwaps];

template <class T> T at(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
template <class T> void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof v); }
bool pointer(uint64_t p) { return p >= 0x10000 && !(p >> 47) && p % 8 == 0; }
void store(uint64_t* where, uint64_t v) { __atomic_store_n(where, v, __ATOMIC_RELEASE); }

bool is_texture(uint64_t t) {
    if (!pointer(t) || !g_game.writable(t, kObject)) return false;
    const uint32_t w = tex_field<uint16_t>(t, kTexWidth), h = tex_field<uint16_t>(t, kTexHeight);
    const uint64_t card = at<uint64_t>(t + kTexCard);
    return at<uint64_t>(t + kView) == t + kViewAt && w && h && w <= kMostSide && h <= kMostSide && pointer(card) && g_game.writable(card, kCardWords * 4);
}

Tile* find(uint64_t key) {
    for (Tile& t : g_tiles)
        if (t.key == key) return &t;
    return nullptr;
}
void put_in(Tile& t) {
    uint64_t* const slot = tile_slot(t.key);
    if (!slot) return;
    const uint64_t now = *slot;
    if (t.ours && now == t.ours && !t.again) return;
    if (!t.ours || now != t.ours) {
        if (!is_texture(now)) return;
        t.theirs = now;
    }
    const uint64_t ours = t.make(t.theirs, t.user);
    if (!ours) return;
    t.ours = ours, t.again = false, t.answers++;
    store(slot, ours);
}
void take_out(Tile& t) {
    uint64_t* const slot = t.ours ? tile_slot(t.key) : nullptr;
    if (slot && *slot == t.ours) store(slot, t.theirs);
    t.ours = 0;
}

}

void swaps_install(const SwapGame& game) { g_game = game; }

bool tile_swap(uint64_t key, SwapMake make, void* user) {
    Tile* t = find(key);
    if (!key || !make || !g_game.take || !tile_known(key)) return false;
    if (!t && !(t = find(0))) return false;
    if (t->key && t->leave) t->leave = 0;
    if (!t->key) *t = {}, t->key = key;
    t->make = make, t->user = user, t->again = true;
    return true;
}
void tile_restore(uint64_t key) {
    Tile* const t = key ? find(key) : nullptr;
    if (!t || t->leave) return;
    take_out(*t);
    t->leave = g_frame + kRestFrames;
}
int tile_answers(uint64_t key) {
    const Tile* const t = key ? find(key) : nullptr;
    return t && !t->leave ? t->answers : -1;
}

void swaps_frame() {
    g_frame++;
    for (Tile& t : g_tiles) {
        if (!t.key) continue;
        if (t.leave) {
            if (static_cast<int32_t>(g_frame - t.leave) >= 0) tile_let_go(t.held), t = {};
            continue;
        }
        if (!t.held && static_cast<int32_t>(g_frame - t.wait) >= 0) t.held = tile_hold(t.key), t.wait = g_frame + kAskAgain;
        if (t.held) put_in(t);
    }
}

uint64_t texture_like(uint64_t theirs, const uint8_t* blocks, int w, int h) {
    if (!is_texture(theirs) || !blocks || w < 4 || h < 4 || w > static_cast<int>(kMostSide) || h > static_cast<int>(kMostSide)) return 0;
    const uint32_t* const card = reinterpret_cast<const uint32_t*>(at<uint64_t>(theirs + kTexCard));
    const uint32_t wide = (static_cast<uint32_t>(w) + kTile - 1) / kTile * kTile, high = (static_cast<uint32_t>(h) + kTile - 1) / kTile * kTile, bytes = wide * high;
    Made* room = nullptr;
    for (Made& m : g_made) {
        const bool again = m.dropped && m.w == wide && m.h == high && g_frame - m.dropped > kRestFrames && at<uint16_t>(m.object + kUses) == kOurUses;
        if (again || (!m.object && !room)) room = &m;
        if (again) break;
    }
    if (!room) return 0;
    if (!room->object) {
        const uint64_t block = reinterpret_cast<uint64_t>(g_game.take(bytes + 2 * kPage));
        if (!block) return 0;
        *room = {(block + kPage - 1) & ~uint64_t{kPage - 1}, wide, high, 0};
    }
    room->dropped = 0;
    uint8_t* const ours = reinterpret_cast<uint8_t*>(room->object);
    uint8_t* const pixels = ours + kPage;
    uint32_t* const mine = reinterpret_cast<uint32_t*>(ours + kObject);
    memset(ours, 0, kPage), memset(pixels, 0, bytes);
    const uint32_t across = static_cast<uint32_t>(w + 3) / 4, down = static_cast<uint32_t>(h + 3) / 4;
    for (uint32_t y = 0; y < down; y++)
        for (uint32_t x = 0; x < across; x++) memcpy(pixels + block16_offset(x, y, wide), blocks + (static_cast<size_t>(y) * across + x) * 16, 16);
    const uint32_t was = card[1] >> kFormatAt & kFormatMask;
    const bool srgb = was == kCardBc1 + 1 || was == kCardBc1 + 3 || was == kCardBc1 + 5 || was == kCardBc7 + 1;
    const uint64_t address = reinterpret_cast<uint64_t>(pixels);
    const uint32_t tw = static_cast<uint32_t>(w) - 1, th = static_cast<uint32_t>(h) - 1;
    memcpy(ours, reinterpret_cast<const void*>(theirs), kObject), memcpy(mine, card, kCardWords * 4);
    mine[0] = static_cast<uint32_t>(address >> 8);
    mine[1] = static_cast<uint32_t>(address >> 40) | (kCardBc7 + srgb) << kFormatAt | (tw & 3) << kWidthLowAt;
    mine[2] = (mine[2] & ~(kWidthHighMask | kHeightMask << kHeightAt)) | tw >> 2 | th << kHeightAt;
    mine[3] = kCardFlat << kKindAt | kCardOrder << kOrderAt | (mine[3] & kLooks);
    mine[5] &= ~kSmoothing;
    put(ours, kView, reinterpret_cast<uint64_t>(ours) + kViewAt), put(ours, kTexCard, reinterpret_cast<uint64_t>(mine)), put(ours, kTexPixels, address);
    put(ours, kTexWidth, static_cast<uint16_t>(w)), put(ours, kTexHeight, static_cast<uint16_t>(h)), put(ours, kTexBytes, bytes);
    put(ours, kTexMips, uint8_t{1}), put(ours, kTexFormat, static_cast<uint8_t>(kFormatBc7 + srgb)), put(ours, kUses, kOurUses);
    tex_publish(ours, kPage), tex_publish(pixels, bytes);
    return reinterpret_cast<uint64_t>(ours);
}

void texture_drop(uint64_t ours) {
    for (Made& m : g_made)
        if (ours && m.object == ours) m.dropped = g_frame ? g_frame : 1;
}

}
}
