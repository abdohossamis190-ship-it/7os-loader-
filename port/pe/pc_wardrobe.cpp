#include "pc_wardrobe.h"

#include <string.h>

#include "../../host/core/wardrobe.h"
#include "../../host/core/watch.h"
#include "../../host/core/world_lists.h"
#include "../win32/pcimage.h"
#include "abi.h"
#include "pc_world.h"
#include "thread.h"

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

constexpr uint32_t kWaitMs = 100;
constexpr uint64_t kMostBytes = 16;
uint64_t g_image;

struct Hook { uint32_t rva; uint8_t first; const char* what; bool told; uint32_t missed; };
enum { kVestHook, kStripHook, kHooks };
Hook g_hooks[kHooks] = {{kPcVestOff, 0xBA, "quitar el chaleco", false, 0}, {kPcStrip, 0x41, "quitar el maquillaje", false, 0}};
struct Ask { int hook; uint64_t object, shown; uint32_t* set; uint8_t back; bool ran; };
Ask* g_ask;

bool changed(const Hook& h) { return g_image && *reinterpret_cast<const volatile uint8_t*>(g_image + h.rva) != h.first; }
void really(const Ask& a) {
    if (a.hook == kVestHook) {
        if (const uint64_t f = watch_original(wardrobe_vest_fn())) reinterpret_cast<void (*)(uint64_t, uint32_t)>(f)(a.object, wardrobe_vest());
    } else if (const uint64_t f = watch_original(wardrobe_strip_fn())) reinterpret_cast<void (*)(uint32_t*, uint8_t, uint64_t)>(f)(a.set, a.back, a.object);
}
void to_mod(void* p) {
    Ask& a = *static_cast<Ask*>(p);
    WorldRef who = {};
    if (a.object && (list_pool_number(Kind::Ped, a.object) == kNoPoolNumber || !list_name_of(a.object, &who) || !(a.shown = pc_world_seen(who)))) return;
    g_ask = &a;
    if (a.hook == kVestHook) reinterpret_cast<MsFn<void, uint64_t>>(g_image + kPcVestOff)(a.shown);
    else reinterpret_cast<MsFn<void, uint32_t, uint8_t, uint64_t>>(g_image + kPcStrip)(*a.set, a.back, a.shown);
    g_ask = nullptr;
    a.ran = true;
}
void through(Ask a) {
    Hook& h = g_hooks[a.hook];
    if (!changed(h)) return really(a);
    const bool done = thread_visit(kWaitMs, &to_mod, &a);
    if (g_ask == &a) g_ask = nullptr;
    if (a.ran) return;
    if (!done && h.missed++ == 0) logf("[pe] +%#x: el mod no ha podido atender una llamada del juego", h.rva);
    really(a);
}
void on_vest(uint64_t object, uint32_t what) {
    if (what == wardrobe_vest()) return through({kVestHook, object, 0, nullptr, 0, false});
    if (const uint64_t f = watch_original(wardrobe_vest_fn())) reinterpret_cast<void (*)(uint64_t, uint32_t)>(f)(object, what);
}
void on_strip(uint32_t* set, uint8_t back, uint64_t object) { through({kStripHook, object, 0, set, back, false}); }

void take_over(int i) {
    Hook& h = g_hooks[i];
    if (h.told || !changed(h)) return;
    const WatchState s = i == kVestHook ? watch_function(wardrobe_vest_fn(), reinterpret_cast<uint64_t>(&on_vest)) : watch_function(wardrobe_strip_fn(), reinterpret_cast<uint64_t>(&on_strip));
    if (s == kWatchWanted) return;
    h.told = true;
    logf("[pe] un mod se pone delante de %s (+%#x): %s", h.what, h.rva, s == kWatchOn ? "hecho" : "no se puede");
}

uint64_t kit_of(uint64_t, uint32_t item) { return wardrobe_kit(item); }
uint64_t outfit_of(uint64_t, uint32_t item) { return wardrobe_outfit(item); }
uint8_t kit_tag(uint32_t item, uint32_t group, uint32_t tag) { return wardrobe_tagged(item, group, tag); }
uint64_t unlock_find(uint64_t table, uint32_t id) { return wardrobe_unlock(table, id); }
uint64_t set_list(uint32_t set) { return wardrobe_set(set); }
uint32_t* set_of(uint32_t* out, uint32_t person, uint32_t look) {
    if (out) *out = wardrobe_set_of(person, look);
    return out;
}
uint64_t item_of(uint64_t list, const uint64_t* id) { return id ? wardrobe_item(list, id[0], id[1]) : 0; }
void vest_off(uint64_t object) {
    if (g_ask && g_ask->hook == kVestHook && g_ask->shown == object) return g_ask->ran = true, really(*g_ask);
    WorldRef who = {};
    if (pc_world_who(object, &who)) wardrobe_vest_off(who);
}
void strip(uint32_t set, uint8_t back, uint64_t object) {
    if (g_ask && g_ask->hook == kStripHook && g_ask->shown == object) {
        g_ask->ran = true;
        Ask mine = *g_ask;
        *mine.set = set, mine.back = back;
        return really(mine);
    }
    WorldRef who = {};
    if (object && !pc_world_who(object, &who)) return;
    wardrobe_strip(set, back, object ? &who : nullptr);
}

}

void pc_wardrobe_install(uint64_t image) {
    g_image = image;
    for (Hook& h : g_hooks) h.told = false, h.missed = 0;
    pc_known(kPcUnlocks, sizeof(uint64_t));
    pc_wardrobe_frame();
}
void pc_wardrobe_frame() {
    if (!g_image) return;
    const uint64_t table = wardrobe_unlocks();
    memcpy(reinterpret_cast<void*>(g_image + kPcUnlocks), &table, sizeof table);
    for (int i = 0; i < kHooks; i++) take_over(i);
}
bool pc_wardrobe_opens(uint64_t at, uint64_t n) {
    return g_image && n <= kMostBytes && ((at == g_image + kPcVestOff && wardrobe_vest_fn()) || (at == g_image + kPcStrip && wardrobe_strip_fn()));
}
uint64_t pc_wardrobe_call(PcCall which) {
    switch (which) {
    case PcCall::KitOf: return reinterpret_cast<uint64_t>(&Ms<&kit_of>::call);
    case PcCall::OutfitOf: return reinterpret_cast<uint64_t>(&Ms<&outfit_of>::call);
    case PcCall::KitTag: return reinterpret_cast<uint64_t>(&Ms<&kit_tag>::call);
    case PcCall::UnlockFind: return reinterpret_cast<uint64_t>(&Ms<&unlock_find>::call);
    case PcCall::SetList: return reinterpret_cast<uint64_t>(&Ms<&set_list>::call);
    case PcCall::SetOf: return reinterpret_cast<uint64_t>(&Ms<&set_of>::call);
    case PcCall::ItemOf: return reinterpret_cast<uint64_t>(&Ms<&item_of>::call);
    case PcCall::VestOff: return reinterpret_cast<uint64_t>(&Ms<&vest_off>::call);
    case PcCall::Strip: return reinterpret_cast<uint64_t>(&Ms<&strip>::call);
    default: return 0;
    }
}

}
}
