#include "mod_keys.h"

#include <stdlib.h>
#include <string.h>

#include "../../host/ui/keyask.h"
#include "../../host/ui/pad.h"
#include "../../host/ui/pckeys.h"
#include "../../host/ui/typing.h"
#include "../../payload/blob/keys.h"
#include "host_api.h"
#include "vfs.h"

namespace vp {
namespace modkeys {
namespace {

constexpr int kModules = 256, kAskedMost = 64;
constexpr uint32_t kSaveMs = 5000;

struct Link { char module[kModName]; Owner* owner; };
Owner* g_owners;
int g_count, g_links, g_changed;
Link* g_link;
const Link* g_last;
bool g_broken, g_news;
uint32_t g_saved_at;
uint16_t g_live;
int g_slot = -1;
bool g_second;
const Owner* g_given_to;
bool g_combos_broken;

void read_into(Profile* p, const VfsFile* f, const char* id) {
    const size_t at = f ? locate(f->data, f->size, id) : 0;
    if (f && at < f->size) memcpy(p->code, f->data + at + kId, kWidth);
}
void link(const char* module, Owner* o) {
    for (int i = 0; i < g_links; i++) {
        if (strcasecmp(g_link[i].module, module)) continue;
        if (g_link[i].owner != o) g_link[i].owner->shared = o->shared = true;
        return;
    }
    if (g_links == kModules) return void(o->shared = true);
    strcpy(g_link[g_links].module, module), g_link[g_links++].owner = o;
}
bool usable(const Owner* o) { return o && o->on && !o->shared; }

Pair keys_on(const Profile& p, unsigned slot, const KeyMap& all) {
    for (unsigned k = 0; k < kPad; k++) if (p.direct(k) == slot + 1) return {static_cast<uint8_t>(k), 0};
    for (unsigned i = 0; i < KeyMap::kCount; i++) {
        if (all.slot[i] != slot + 1) continue;
        const uint32_t main = kBase[i], extra = keyask_extra(static_cast<int>(i));
        return {static_cast<uint8_t>(p.direct(main) == kSame ? main : 0), static_cast<uint8_t>(extra && p.direct(extra) == kSame ? extra : 0)};
    }
    return {0, 0};
}
void note(unsigned slot, bool up, const KeyMap& all) {
    for (int i = 0; i < g_count; i++) {
        Owner& o = g_owners[i];
        if (!usable(&o)) continue;
        if (up) { o.released[slot] = o.held[slot], o.held[slot] = {0, 0}; continue; }
        if (!o.changed) continue;
        const Pair p = o.held[slot] = keys_on(o.map, slot, all);
        if (p.main) o.pressed[p.main] = 1;
        if (p.extra) o.pressed[p.extra] = 1;
    }
}
void tell_both(unsigned slot, bool up, KeyHandler tell) {
    g_slot = static_cast<int>(slot);
    g_second = false, tell(0, 1, 0, 0, 0, up, up);
    g_second = true, tell(0, 1, 0, 0, 0, up, up);
    g_slot = -1;
}
void on_buttons(uint16_t up, uint16_t down, const KeyMap& all, KeyHandler tell) {
    const auto each = [&](uint16_t slots, bool is_up) {
        for (unsigned i = 0; i < KeyMap::kCount; i++) {
            if (!(slots >> i & 1)) continue;
            note(i, is_up, all);
            if (tell && g_changed) tell_both(i, is_up, tell);
        }
    };
    each(up, true), each(down, false);
    g_live = static_cast<uint16_t>((g_live & ~up) | down);
}
void on_lost(const KeyMap& all, KeyHandler tell) {
    if (g_live) on_buttons(g_live, 0, all, tell);
    for (int i = 0; i < g_count; i++) memset(g_owners[i].pressed, 0, sizeof g_owners[i].pressed);
}

Pair keys_of_combo(const Owner& o, uint32_t buttons) {
    if (!(buttons & kPadPanel)) return {0, 0};
    if (buttons & kPadOptions) return {static_cast<uint8_t>(pckey_usual(kPcKeyCount - 1).vk), static_cast<uint8_t>(keyask_extra(kPcKeyCount - 1))};
    for (unsigned i = 0; i < KeyMap::kCount; i++)
        if (buttons & pckey_usual(static_cast<int>(i)).button) return keys_on(o.map, i, pckeys_map());
    return {0, 0};
}
bool is_one(const Pair& p, uint32_t vk) { return vk && (p.main == vk || p.extra == vk); }
bool combo_hides_key(const Owner& o, uint32_t vk) {
    return (o.now.hide_from && is_one(keys_of_combo(o, o.combo.from), vk)) || (o.now.hide_to && is_one(keys_of_combo(o, o.combo.to), vk));
}
void on_held(uint32_t pad, KeyHandler tell) {
    for (int i = 0; i < g_count; i++) {
        Owner& o = g_owners[i];
        if (!usable(&o) || !o.combo.any()) continue;
        const bool was = o.now.on;
        o.now.frame(o.combo, pad);
        if (o.now.on == was) continue;
        if (o.now.on) o.given = keys_of_combo(o, o.combo.from), o.given_pressed = static_cast<uint8_t>((o.given.main ? 1 : 0) | (o.given.extra ? 2 : 0));
        g_given_to = &o;
        if (tell && o.given.main) tell(o.given.main, 1, 0, 0, 0, was, was);
        if (tell && o.given.extra) tell(o.given.extra, 1, 0, 0, 0, was, was);
        g_given_to = nullptr;
    }
}

bool tells_which(const Profile& p) {
    int n = 0;
    for (unsigned k = 0; k < kPad; k++) n += p.direct(k) != kSame;
    return n && n <= kAskedMost;
}
void on_frame(uint32_t ms) {
    if (!g_news || ms - g_saved_at < kSaveMs) return;
    g_news = false, g_saved_at = ms;
    char* const out = static_cast<char*>(malloc(static_cast<size_t>(g_count) * kRecord));
    if (!out) return;
    size_t n = 0;
    for (int i = 0; i < g_count; i++)
        if (const Owner& o = g_owners[i]; !o.shared && tells_which(o.asked)) encode(out + n, o.id, o.asked), n += kRecord;
    if (n && !vfs_write(kAskedPath, out, n)) host_log("[teclas] no se guarda por que teclas pregunta cada mod");
    free(out);
}

constexpr uint16_t kXInput[KeyMap::kCount] = {1, 8, 2, 4, 0x8000, 0x2000, 0x1000, 0x4000, 0x100, 0x200, 0, 0, 0x40, 0x80};
constexpr unsigned kL2 = 10, kR2 = 11;
struct XPad { uint16_t buttons; uint8_t lt, rt; };
uint8_t how_much(const XPad& p, unsigned slot) { return slot == kL2 ? p.lt : slot == kR2 ? p.rt : p.buttons & kXInput[slot] ? 255 : 0; }

constexpr uint32_t kFirstPadKey = 0xC3;
constexpr int8_t kPadKeySlot[] = {6, 5, 7, 4, 9, 8, 10, 11, 0, 2, 3, 1, -1, -1, 12, 13};
uint32_t pad_key_told(const Owner* o, uint32_t vk) {
    const int slot = kPadKeySlot[vk - kFirstPadKey];
    if (slot < 0) return vk;
    for (uint32_t i = 0; i < sizeof kPadKeySlot; i++)
        if (kPadKeySlot[i] >= 0 && o->map.slot(kPad + static_cast<unsigned>(kPadKeySlot[i]), {}) == static_cast<unsigned>(slot) + 1) return kFirstPadKey + i;
    return 0;
}
uint32_t pad_key_button(uint32_t vk) {
    const int slot = kPadKeySlot[vk - kFirstPadKey];
    return slot >= 0 ? pckey_usual(slot).button : vk - kFirstPadKey == 12 ? kPadOptions : kPadPanel;
}

}

void start_with(const ModList& list) {
    if (g_owners || !list.count) return;
    g_owners = static_cast<Owner*>(calloc(static_cast<size_t>(list.count), sizeof(Owner)));
    g_link = static_cast<Link*>(calloc(kModules, sizeof(Link)));
    if (!g_owners || !g_link) return free(g_owners), free(g_link), g_owners = nullptr, void(g_link = nullptr);
    const VfsFile *mine = vfs_bring(kPath), *asked = vfs_bring(kAskedPath);
    g_broken = mine && !verify(mine->data, mine->size);
    if (g_broken) host_log("[teclas] lo guardado de los botones de cada mod no se entiende: no se usa ni se toca"), mine = nullptr;
    if (asked && !verify(asked->data, asked->size, true)) asked = nullptr;
    const VfsFile* combos = vfs_bring(kComboPath);
    g_combos_broken = combos && !combos_verify(combos->data, combos->size);
    if (g_combos_broken) host_log("[teclas] lo guardado de las combinaciones no se entiende: no se usa ni se toca"), combos = nullptr;
    for (g_count = 0; g_count < list.count; g_count++) {
        const ListedMod& m = list.mod[g_count];
        Owner& o = g_owners[g_count];
        id_of(m.key, m.usb, o.id);
        o.map.reset(), o.asked.reset();
        read_into(&o.map, mine, o.id), read_into(&o.asked, asked, o.id);
        if (combos) combos_find(combos->data, combos->size, o.id, &o.combo);
        o.on = m.is_on, o.changed = !o.map.empty();
        o.shared = !m.modules[0] || strlen(m.key) >= kModKey - 1 || strlen(m.modules) >= kModModules - 1;
        for (int j = 0; j < g_count; j++) if (!strcmp(o.id, g_owners[j].id)) o.shared = g_owners[j].shared = true;
        if (!o.on) continue;
        char module[kModName];
        for (size_t at = 0; mods_module(m, &at, module);) link(module, &o);
    }
    for (int i = 0; i < g_count; i++) g_changed += g_owners[i].changed;
    if (g_changed) host_log("[teclas] hay mods con sus propios botones");
}
void start() {
    KeyMap map;
    if (const VfsFile* const f = vfs_bring(kKeyMapPath); f && !map.decode(f->data, f->size)) host_log("[teclas] los botones guardados no se entienden: los de siempre");
    pckeys_apply(map);
    size_t size = 0;
    char* const text = vfs_load("vimodloader/mods.txt", &size);
    ModList* const list = text ? static_cast<ModList*>(malloc(sizeof(ModList))) : nullptr;
    if (list) mods_read(list, text, size), start_with(*list);
    free(list), free(text);
}

Owner* of_mod(const ListedMod& mod) {
    char id[kId + 1];
    id_of(mod.key, mod.usb, id);
    for (int i = 0; i < g_count; i++)
        if (!strcmp(g_owners[i].id, id)) return g_owners[i].shared || g_broken ? nullptr : &g_owners[i];
    return nullptr;
}
Owner* of_module(const char* module) {
    if (!module || !g_links) return nullptr;
    if (!g_last || strcasecmp(g_last->module, module)) {
        g_last = nullptr;
        for (int i = 0; i < g_links && !g_last; i++) if (!strcasecmp(g_link[i].module, module)) g_last = &g_link[i];
    }
    return g_last && usable(g_last->owner) ? g_last->owner : nullptr;
}

bool save(Owner* o, const Profile& before, const Profile& after) {
    if (!o || g_broken || o->shared || !Profile::check(after.code)) return false;
    const VfsFile* const f = vfs_bring(kPath);
    const size_t size = f ? f->size : 0, at = f ? locate(f->data, size, o->id) : 0, whole = at == size ? size + kRecord : size;
    if (f && !verify(f->data, size)) return false;
    if (whole > kMost * kRecord || (at < size ? memcmp(f->data + at + kId, before.code, kWidth) != 0 : !before.empty())) return false;
    char* const out = static_cast<char*>(malloc(whole));
    if (!out) return false;
    if (size) memcpy(out, f->data, size);
    encode(out + at, o->id, after);
    const bool good = vfs_write(kPath, out, whole);
    free(out);
    if (!good) return false;
    o->map = after;
    g_changed += !after.empty() - o->changed;
    return o->changed = !after.empty(), true;
}
bool save_common(const KeyMap& map) {
    char text[KeyMap::kCount + 1];
    map.encode(text);
    return vfs_write(kKeyMapPath, text, KeyMap::kCount) && (pckeys_apply(map), true);
}

bool save_combo(Owner* o, const Combo& combo) {
    if (!o || o->shared || g_combos_broken || (combo.any() && !combo_valid(combo))) return false;
    const VfsFile* const f = vfs_bring(kComboPath);
    const size_t size = f ? f->size : 0;
    if (f && !combos_verify(f->data, size)) return false;
    char* const out = static_cast<char*>(malloc(size + kComboLine));
    if (!out) return false;
    const size_t n = combos_put(f ? f->data : "", size, o->id, combo, out);
    const bool good = n <= kMost * kComboLine && vfs_write(kComboPath, out, n);
    free(out);
    if (good) o->combo = combo, o->now = ComboState(), o->given = {0, 0}, o->given_pressed = 0;
    return good;
}

void claimed(Owner* o, uint32_t vk) {
    if (o && vk < kPad && valid(vk) && o->asked.direct(vk) == kSame) o->asked.code[vk] = 'A', g_news = true;
}
int state(Owner* o, uint32_t vk, bool spend) {
    if (!o || vk >= kPad || !valid(vk) || typing_down(vk)) return -1;
    claimed(o, vk);
    if (o->combo.any()) {
        const uint8_t bit = vk == o->given.main ? 1 : vk == o->given.extra ? 2 : 0;
        if (bit && (o->now.on || o->given_pressed & bit)) {
            const int out = (o->now.on ? 0x8000 : 0) | (o->given_pressed & bit ? 1 : 0);
            if (spend) o->given_pressed = static_cast<uint8_t>(o->given_pressed & ~bit);
            return out;
        }
        if (combo_hides_key(*o, vk)) {
            if (spend) keys_state(vk);
            return 0;
        }
        keys_polled();
    }
    if (!o->changed) return -1;
    if (o->map.direct(vk) == kSame) {
        keyask_asked(vk);
        if (pckey_index(vk) == kPcKeyCount - 1) return -1;
    }
    keys_polled();
    bool held = false;
    for (const Pair& p : o->held) held = held || p.main == vk || p.extra == vk;
    const int out = (held ? 0x8000 : 0) | o->pressed[vk];
    if (spend) o->pressed[vk] = 0;
    return out;
}
uint32_t told(Owner* o, uint32_t vk, bool up) {
    if (g_given_to) return o == g_given_to ? vk : 0;
    const bool own = o && o->changed, pad_key = vk >= kFirstPadKey && vk < kFirstPadKey + sizeof kPadKeySlot;
    if (o && o->combo.any() && g_slot < 0 && (pad_key ? o->now.hides(o->combo, pad_key_button(vk), false) : keys_telling() >= 0 && combo_hides_key(*o, vk))) return 0;
    if (g_slot >= 0) {
        if (!o || (!own && !up)) return 0;
        const Pair& p = up ? o->released[g_slot] : o->held[g_slot];
        return g_second ? p.extra : p.main;
    }
    if (!own) return vk;
    const int row = keys_telling();
    if (row >= 0) return row == kPcKeyCount - 1 && o->map.direct(vk) == kSame ? vk : 0;
    return pad_key ? pad_key_told(o, vk) : vk;
}
uint32_t buttons(const Owner* o, uint32_t pad) {
    if (o && o->combo.any()) pad = o->now.seen(o->combo, pad);
    if (!o || !o->changed) return pad;
    uint32_t out = pad;
    for (unsigned i = 0; i < KeyMap::kCount; i++) {
        const unsigned from = o->map.slot(kPad + i, {});
        const uint32_t to = pckey_usual(static_cast<int>(i)).button;
        out = from && (pad & pckey_usual(static_cast<int>(from) - 1).button) ? out | to : out & ~to;
    }
    return out;
}
void pad_state(const Owner* o, void* xinput) {
    if (o && xinput && o->combo.any()) o->now.seen_xinput(o->combo, xinput);
    if (!o || !o->changed || !xinput) return;
    constexpr uint8_t kPressed = 30;
    XPad in;
    memcpy(&in, xinput, sizeof in);
    XPad out = in;
    for (unsigned i = 0; i < KeyMap::kCount; i++) {
        const unsigned from = o->map.slot(kPad + i, {});
        const uint8_t v = from ? how_much(in, from - 1) : 0;
        if (i == kL2) out.lt = v;
        else if (i == kR2) out.rt = v;
        else out.buttons = static_cast<uint16_t>(v > kPressed ? out.buttons | kXInput[i] : out.buttons & ~kXInput[i]);
    }
    memcpy(xinput, &out, sizeof out);
}

const KeyRoutes* routes() {
    static constexpr KeyRoutes all = {&on_held, &on_buttons, &on_lost, &on_frame};
    return &all;
}

}
}
