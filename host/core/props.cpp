#include "props.h"

#include <stddef.h>
#include <string.h>

#include "heaps.h"

namespace vp {
namespace {

PropsGame g_game;

struct Pool {
    uint64_t first, unknown;
    uint32_t size, count, used, most, next, gap[3];
    uint64_t lock[4];
};
static_assert(offsetof(Pool, size) == 0x10 && offsetof(Pool, next) == 0x20 && offsetof(Pool, lock) == 0x30 && sizeof(Pool) == 0x50, "reserva");

struct Constants {
    uint64_t first, unknown;
    uint32_t next, gap;
    uint64_t free;
    uint32_t words, count;
};
static_assert(offsetof(Constants, next) == 0x10 && offsetof(Constants, free) == 0x18 && offsetof(Constants, words) == 0x20, "constantes");
constexpr uint32_t kConstantSize = 16, kMostWords = 1 << 20, kSpareConstants = 16;

constexpr uint32_t kCardSize = 32, kMostCards = 1 << 22;
constexpr uint32_t kSpareCards = 1024;
constexpr uint64_t kSpareRoom = kHeapVeryLow;

bool pointer(uint64_t p) { return p >= 0x10000 && !(p >> 47); }
Pool* pool(int which) { return reinterpret_cast<Pool*>(g_game.cards) + which; }
template <class T> bool there(uint64_t at) { return pointer(at) && g_game.readable(at, sizeof(T)); }
bool sound(const Pool& p) {
    return pointer(p.first) && p.size && p.count <= kMostCards && p.used <= p.count && p.next < p.count && g_game.readable(p.first, uint64_t{p.count} * (p.size + sizeof(uint32_t)));
}
bool spare(const Constants& c, uint32_t needed) {
    if (!pointer(c.first) || !pointer(c.free) || !c.words || c.words > kMostWords || c.count > c.words * 32 || !g_game.readable(c.free, uint64_t{c.words} * sizeof(uint32_t))) return false;
    const uint32_t* const free = reinterpret_cast<const uint32_t*>(c.free);
    needed += c.count / kSpareConstants;
    for (uint32_t i = 0, have = 0; i < c.words; i++)
        if ((have += static_cast<uint32_t>(__builtin_popcount(__atomic_load_n(&free[i], __ATOMIC_RELAXED)))) >= needed) return true;
    return false;
}
bool spare(const Pool& p) { return sound(p) && p.count - p.used > kSpareCards; }

}

void props_use(const PropsGame& game) { g_game = game; }
const PropsGame& props_game() { return g_game; }
bool props_known() {
    const PropsGame& g = g_game;
    return g.make_buffer && g.set_picture && g.cards && g.take_constants && g.constants && g.lock_take && g.lock_release && g.readable && g.take;
}

bool props_room(size_t bytes) {
    HeapRoom r;
    return heap_room(0, &r) && r.free >= kSpareRoom && r.free - kSpareRoom >= bytes;
}
bool props_work_room(uint64_t work, size_t kept) { return heap_fits(work, kept, kSpareRoom); }
bool props_buffer_room(size_t bytes) { return props_known() && there<Pool>(g_game.cards + sizeof(Pool)) && spare(*pool(1)) && props_room(bytes); }

uint32_t* props_card() {
    if (!props_known() || !there<Pool>(g_game.cards)) return nullptr;
    Pool& p = *pool(0);
    uint32_t* card = nullptr;
    reinterpret_cast<void (*)(void*)>(g_game.lock_take)(p.lock);
    if (spare(p) && p.size == kCardSize) {
        const uint32_t* const after = reinterpret_cast<const uint32_t*>(p.first + uint64_t{p.size} * p.count);
        card = reinterpret_cast<uint32_t*>(p.first + uint64_t{p.size} * p.next);
        p.next = after[p.next];
        if (++p.used > p.most) p.most = p.used;
    }
    reinterpret_cast<void (*)(void*)>(g_game.lock_release)(p.lock);
    return card;
}

void* props_constants(size_t bytes) {
    if (!props_known() || !bytes || !there<Constants>(g_game.constants)) return nullptr;
    const Constants& c = *reinterpret_cast<const Constants*>(g_game.constants);
    const uint64_t first = c.first;
    if (!spare(c, static_cast<uint32_t>((bytes + kConstantSize - 1) / kConstantSize))) return nullptr;
    const uint64_t at = reinterpret_cast<uint64_t (*)(size_t)>(g_game.take_constants)(bytes);
    return at >= first && pointer(at) ? reinterpret_cast<void*>(at) : nullptr;
}

}
