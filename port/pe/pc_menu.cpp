#include "pc_menu.h"

#include <stdlib.h>
#include <string.h>

#include "../../host/core/menuhooks.h"
#include "../win32/pcimage.h"
#include "abi.h"
#include "host_api.h"
#include "pc_code.h"
#include "thread.h"

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

constexpr uint32_t kBinary = 0x30464252;
constexpr uint32_t kChosen = 0xB841988C;
constexpr uint32_t kLongMs = 100, kShortMs = 2;
constexpr uint8_t kJump = 0xE9;
constexpr uint32_t kOwnRow = 1u << kModRows;

uint64_t g_image;
bool g_asked, g_on;
const void* g_given;
RowWords g_row{};
void (*g_chosen)();
uint32_t g_row_event;
bool g_row_busy;
uint32_t g_listed, g_mod_rows, g_picked;
bool g_passed;
constexpr RowWords kModWords[kModRows] = {
    {"PREFAB_List_Item_VIMod1", "VIMOD_ROW_1", "VIMod_Open_1"},
    {"PREFAB_List_Item_VIMod2", "VIMOD_ROW_2", "VIMod_Open_2"},
    {"PREFAB_List_Item_VIMod3", "VIMOD_ROW_3", "VIMod_Open_3"},
    {"PREFAB_List_Item_VIMod4", "VIMOD_ROW_4", "VIMod_Open_4"},
    {"PREFAB_List_Item_VIMod5", "VIMOD_ROW_5", "VIMod_Open_5"},
};
struct Kept { uint8_t* bytes; uint32_t size, from_size; uint64_t from; uint32_t rows; };
constexpr int kKept = 4;
Kept g_kept[kKept];
int g_next_kept;

uint64_t mark_of(const uint8_t* p, uint32_t n) {
    uint64_t h = 14695981039346656037ull, v = 0;
    for (; n >= sizeof v; p += sizeof v, n -= sizeof v)
        memcpy(&v, p, sizeof v), h = (h ^ v) * 1099511628211ull, h ^= h >> 29;
    for (; n; p++, n--) h = (h ^ *p) * 1099511628211ull;
    return h;
}

uint32_t rows_wanted() { return __atomic_load_n(&g_mod_rows, __ATOMIC_ACQUIRE) | (g_chosen ? kOwnRow : 0); }

void tell_text(const char* field, const char* value) {
    static int told;
    if (told < 40) {
        ++told;
        logf("[menu] layout field %s = %s", field, value);
    }
}

uint8_t* rows_put(const void* data, uint32_t size, uint32_t rows, uint32_t* made) {
    uint8_t* last = nullptr;
    for (int i = 0; i <= kModRows; i++) {
        const int slot = i == kModRows ? kModRows : kModRows - 1 - i;
        if (!(rows >> slot & 1)) continue;
        const size_t room = row_room(size);
        uint8_t* const out = static_cast<uint8_t*>(malloc(room));
        const RowWords& words = slot == kModRows ? g_row : kModWords[slot];
        const RowAdd result = out ? row_add(data, size, words, out, room, made, &tell_text) : RowAdd::NoRoom;
        free(last);
        last = nullptr;
        if (result != RowAdd::Done) return free(out), nullptr;
        data = last = out;
        size = *made;
    }
    return last;
}

const void* with_rows(const void* data, uint32_t* size) {
    const uint32_t rows = rows_wanted();
    if (!rows || !data || !row_wanted(data, *size)) return data;
    while (__atomic_exchange_n(&g_row_busy, true, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
    const uint64_t from = mark_of(static_cast<const uint8_t*>(data), *size);
    const Kept* found = nullptr;
    for (const Kept& k : g_kept)
        if (k.bytes && k.from == from && k.from_size == *size && k.rows == rows) found = &k;
    if (!found) {
        uint32_t made = 0;
        uint8_t* const out = rows_put(data, *size, rows, &made);
        if (out) {
            Kept& k = g_kept[g_next_kept++ % kKept];
            free(k.bytes);
            k = {out, made, *size, from, rows};
            found = &k;
        } else {
            static int told;
            if (told++ < 8) logf("[menu] VIModLoader pause-menu rows could not be inserted");
        }
    }
    if (found) data = found->bytes, *size = found->size;
    __atomic_store_n(&g_listed, found ? rows : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_row_busy, false, __ATOMIC_RELEASE);
    return data;
}

using PcLayout = MsFn<uint64_t, void*, uint64_t, const void*, uint32_t, const char*, uint64_t>;
using PcEvent = MsFn<uint64_t, void*, uint32_t, const UiEvent*>;

uint64_t real_layout(void* reader, uint64_t, const void* data, uint32_t size, const char* name, uint64_t extra) {
    const LayoutFn real = menuhooks_layout();
    static int told;
    if (data != g_given && told < 4) told++, logf("[menu] another mod changed a menu layout (%u bytes)", size);
    // Keep VIModLoader's insertion point: rows are added immediately before
    // the final layout hook forwards the modified binary layout to the game.
    data = with_rows(data, &size);
    return real ? real(reader, data, size, name, extra) : 0;
}
uint64_t real_event(void* manager, uint32_t channel, const UiEvent* event) {
    const EventFn real = menuhooks_event();
    g_passed = true;
    return real ? real(manager, channel, event) : 0;
}
uint64_t buttons(void*, const void*) { return 0; }

uint32_t first_word(const void* p) {
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}
bool changed(uint32_t rva) {
    return g_image && (pc_hooked(rva) || *reinterpret_cast<const uint8_t*>(g_image + rva) == kJump);
}
struct Layout { void* reader; const void* data; uint32_t size; const char* name; uint64_t extra, result; };
void mod_layout(void* p) {
    Layout& a = *static_cast<Layout*>(p);
    g_given = a.data;
    a.result = reinterpret_cast<PcLayout>(g_image + kPcLayout)(a.reader, 0, a.data, a.size, a.name, a.extra);
}
void tell_layout(const void* data, uint32_t size) {
    constexpr int kFirst = 12, kMost = 80;
    static int seen, told;
    const uint32_t kind = first_word(data);
    if ((__atomic_fetch_add(&seen, 1, __ATOMIC_RELAXED) >= kFirst && kind != kBinary) ||
        __atomic_fetch_add(&told, 1, __ATOMIC_RELAXED) >= kMost) return;
    logf("[menu] layout observed: type=%08x bytes=%u", kind, size);
}

uint64_t on_layout(void* reader, const void* data, uint32_t size, const char* name, uint64_t extra) {
    if (data && size > sizeof kBinary) tell_layout(data, size);
    if (data && size > sizeof kBinary && changed(kPcLayout) && first_word(data) == kBinary) {
        Layout a = {reader, data, size, name, extra, 0};
        if (thread_visit(kLongMs, &mod_layout, &a)) return a.result;
        logf("[menu] VISE settings layout passed without a game-thread visit (%u bytes)", size);
    }
    return real_layout(reader, 0, data, size, name, extra);
}

struct Event { void* manager; uint32_t channel; const UiEvent* event; uint64_t result; };
void tell_chosen(uint32_t channel, const UiEvent& e, bool kept) {
    static int told;
    static uint32_t last_channel, last_who;
    if (e.what != kChosen || told >= 30 || (channel == last_channel && e.who == last_who)) return;
    told++;
    last_channel = channel;
    last_who = e.who;
    logf("[menu] selected row: channel=%08x row=%08x%s", channel, e.who, kept ? " (handled by mod)" : "");
}

void mod_event(void* p) {
    Event& a = *static_cast<Event*>(p);
    g_passed = false;
    a.result = reinterpret_cast<PcEvent>(g_image + kPcEvent)(a.manager, a.channel, a.event);
    tell_chosen(a.channel, *a.event, !g_passed);
}
bool mod_row_picked(uint32_t event) {
    static const uint32_t events[kModRows] = {
        row_hash(kModWords[0].event), row_hash(kModWords[1].event), row_hash(kModWords[2].event),
        row_hash(kModWords[3].event), row_hash(kModWords[4].event)
    };
    for (int i = 0; i < kModRows; i++) {
        if (event != events[i]) continue;
        if (__atomic_load_n(&g_mod_rows, __ATOMIC_ACQUIRE) >> i & 1) {
            host_own_page(true);
            __atomic_fetch_or(&g_picked, 1u << i, __ATOMIC_ACQ_REL);
        }
        return true;
    }
    return false;
}

uint64_t on_event(void* manager, uint32_t channel, const UiEvent* event) {
    if (event && g_chosen && channel == kRowChannel && event->what == kChosen && event->who == g_row_event)
        return g_chosen(), 1;
    if (event && channel == kRowChannel && event->what == kChosen && mod_row_picked(event->who)) return 1;
    if (event && changed(kPcEvent)) {
        Event a = {manager, channel, event, 0};
        if (thread_visit(event->what == kChosen ? kLongMs : kShortMs, &mod_event, &a)) return a.result;
        menuhooks_unseen();
        static int lost;
        if (event->what == kChosen && lost++ < 10)
            logf("[menu] selected row passed without a game-thread visit: channel=%08x row=%08x", channel, event->who);
    }
    return real_event(manager, channel, event);
}

}

void pc_menu_install(uint64_t image) {
    g_image = image;
    g_asked = g_on = false;
    g_given = nullptr;
    g_row = {};
    g_chosen = nullptr;
    g_row_event = 0;
    g_row_busy = false;
    g_listed = 0;
    g_mod_rows = 0;
    g_picked = 0;
    for (Kept& k : g_kept) free(k.bytes), k = {};
    g_next_kept = 0;
}
uint64_t pc_menu_call(PcCall which) {
    switch (which) {
    case PcCall::MenuLayout: return reinterpret_cast<uint64_t>(&Ms<&real_layout>::call);
    case PcCall::MenuEvent: return reinterpret_cast<uint64_t>(&Ms<&real_event>::call);
    case PcCall::MenuButtons: return reinterpret_cast<uint64_t>(&Ms<&buttons>::call);
    default: return 0;
    }
}
bool pc_menu_opens(uint64_t at, uint64_t size) {
    if (!g_image || !menuhooks_known()) return false;
    constexpr uint32_t sites[] = {kPcLayout, kPcEvent, kPcButtons};
    for (const uint32_t rva : sites)
        if (at >= g_image + rva && size <= kPcMenuEntry && at + size <= g_image + rva + kPcMenuEntry) return true;
    return false;
}
void pc_menu_row(const RowWords& words, void (*chosen)()) {
    g_row = words;
    g_row_event = chosen ? row_hash(words.event) : 0;
    g_chosen = chosen;
}

const char* pc_menu_mod_label(int slot) {
    return slot >= 0 && slot < kModRows ? kModWords[slot].label : nullptr;
}
void pc_menu_mod_row(int slot, bool on) {
    if (slot < 0 || slot >= kModRows) return;
    const uint32_t bit = 1u << slot;
    if (on) __atomic_fetch_or(&g_mod_rows, bit, __ATOMIC_ACQ_REL);
    else __atomic_fetch_and(&g_mod_rows, ~bit, __ATOMIC_ACQ_REL);
}
bool pc_menu_mod_listed(int slot) {
    return slot >= 0 && slot < kModRows && ((__atomic_load_n(&g_listed, __ATOMIC_ACQUIRE) >> slot) & 1);
}
uint32_t pc_menu_mod_picked() {
    return __atomic_exchange_n(&g_picked, 0, __ATOMIC_ACQ_REL);
}
bool pc_menu_on() { return g_on; }

void pc_menu_frame() {
    if (!g_asked && (changed(kPcLayout) || changed(kPcEvent))) {
        g_asked = true;
        host_allow_pause();
        logf("[menu] VISE settings requested a row in the pause menu");
    }
    if (g_on || !(g_asked || rows_wanted())) return;
    g_on = menuhooks_ask(&on_layout, &on_event);
    if (g_on) logf("[menu] VISE settings pause-menu hook installed");
}

}
}
