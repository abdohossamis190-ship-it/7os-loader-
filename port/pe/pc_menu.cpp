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
constexpr int kKept = 4;

uint64_t g_image;
bool g_asked, g_on;
const void* g_given;
bool g_passed;
RowWords g_row{};
void (*g_chosen)();
uint32_t g_row_event;
struct Kept { uint8_t* bytes; uint32_t size, from_size; uint64_t from; } g_kept[kKept];
int g_next_kept;

uint64_t mark_of(const uint8_t* p, uint32_t n) {
    uint64_t h = 14695981039346656037ull, v = 0;
    for (; n >= sizeof v; p += sizeof v, n -= sizeof v)
        memcpy(&v, p, sizeof v), h = (h ^ v) * 1099511628211ull, h ^= h >> 29;
    for (; n; p++, n--) h = (h ^ *p) * 1099511628211ull;
    return h;
}

const void* with_rows(const void* data, uint32_t* size) {
    if (!g_chosen || !data || !row_wanted(data, *size)) return data;
    const uint64_t from = mark_of(static_cast<const uint8_t*>(data), *size);
    for (const Kept& k : g_kept)
        if (k.bytes && k.from == from && k.from_size == *size) return *size = k.size, k.bytes;

    const size_t room = row_room(*size);
    uint8_t* const out = static_cast<uint8_t*>(malloc(room));
    if (!out) return data;
    uint32_t made = 0;
    const RowAdd result = row_add(data, *size, g_row, out, room, &made);
    if (result != RowAdd::Done) {
        free(out);
        static int told;
        if (told++ < 8) logf("[menu] VISE settings row not inserted: %s", row_add_name(result));
        return data;
    }
    Kept& k = g_kept[g_next_kept++ % kKept];
    free(k.bytes);
    k = {out, made, *size, from};
    *size = made;
    return out;
}

using PcLayout = MsFn<uint64_t, void*, uint64_t, const void*, uint32_t, const char*, uint64_t>;
using PcEvent = MsFn<uint64_t, void*, uint32_t, const UiEvent*>;

uint64_t real_layout(void* reader, uint64_t, const void* data, uint32_t size, const char* name, uint64_t extra) {
    const LayoutFn real = menuhooks_layout();
    static int told;
    if (data != g_given && told < 4) told++, logf("[menu] another mod changed a menu layout (%u bytes)", size);
    // Match VIModLoader: modify the layout at the final forwarding point.
    // The binary-layout path in on_layout() calls the game's original function
    // directly, so inserting rows there would be skipped entirely.
    const void* const inserted = with_rows(data, &size);
    return real ? real(reader, inserted, size, name, extra) : 0;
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
uint64_t on_layout(void* reader, const void* data, uint32_t size, const char* name, uint64_t extra) {
    if (data && size > sizeof kBinary && changed(kPcLayout) && first_word(data) == kBinary) {
        Layout a = {reader, data, size, name, extra, 0};
        if (thread_visit(kLongMs, &mod_layout, &a)) return a.result;
        logf("[menu] VISE settings menu layout skipped: game thread was busy");
    }
    return real_layout(reader, 0, data, size, name, extra);
}

struct Event { void* manager; uint32_t channel; const UiEvent* event; uint64_t result; };
void mod_event(void* p) {
    Event& a = *static_cast<Event*>(p);
    g_passed = false;
    a.result = reinterpret_cast<PcEvent>(g_image + kPcEvent)(a.manager, a.channel, a.event);
}
uint64_t on_event(void* manager, uint32_t channel, const UiEvent* event) {
    if (event && g_chosen && channel == kRowChannel && event->what == kChosen && event->who == g_row_event)
        return g_chosen(), 1;
    if (event && changed(kPcEvent)) {
        Event a = {manager, channel, event, 0};
        if (thread_visit(event->what == kChosen ? kLongMs : kShortMs, &mod_event, &a)) return a.result;
        menuhooks_unseen();
    }
    return real_event(manager, channel, event);
}

}

void pc_menu_install(uint64_t image) {
    g_image = image;
    g_asked = g_on = false;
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
void pc_menu_frame() {
    if (g_on || !g_chosen || !(changed(kPcLayout) || changed(kPcEvent))) return;
    if (!g_asked) {
        g_asked = true;
        host_allow_pause();
        logf("[menu] VISE settings requested a row in the pause menu");
    }
    g_on = menuhooks_ask(&on_layout, &on_event);
    if (g_on) logf("[menu] VISE settings pause-menu hook installed");
}

}
}
