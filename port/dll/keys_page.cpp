#include "keys_page.h"

#include <string.h>

#include "keyask.h"
#include "mod_keys.h"
#include "pad.h"
#include "pckeys.h"

extern "C" int snprintf(char* out, size_t room, const char* format, ...);

namespace vp {
namespace {
using namespace modkeys;

constexpr int kRows = 8;
constexpr unsigned kButtons = KeyMap::kCount + 1;
constexpr uint16_t kOpener = 0xFFFF;
enum class Ask : uint8_t { No, Old, New };

struct Page {
    bool open;
    Owner* owner;
    bool common;
    char name[kModName];
    KeyMap all;
    Profile before, mine;
    uint16_t key[kWidth + 1];
    int count, cursor, top;
    bool saved, failed;
    Ask ask;
    bool ready, few;
    uint32_t best;
    Combo combo;
};
Page g;

void list_keys() {
    bool there[kWidth] = {};
    const auto add = [&](unsigned k) { if (valid(k) && !there[k]) there[k] = true, g.key[g.count++] = static_cast<uint16_t>(k); };
    for (unsigned k = 0; k < kWidth; k++) if (g.owner->asked.direct(k) != kSame || g.mine.direct(k) != kSame) add(k);
    for (const uint8_t k : kBase) add(k);
    add('H');
    for (unsigned k = kPad; k < kWidth; k++) add(k);
    for (unsigned k = 'A'; k <= 'Z'; k++) add(k);
    for (unsigned k = 0; k < kPad; k++) add(k);
}
bool dirty() { return g.common ? g.all.pack() != pckeys_map().pack() : memcmp(g.before.code, g.mine.code, kWidth) != 0; }
void save_it() {
    g.saved = !dirty() || (g.common ? save_common(g.all) : save(g.owner, g.before, g.mine));
    g.failed = !g.saved;
    if (g.saved) g.before = g.mine;
}
void change(uint32_t hit) {
    g.saved = g.failed = false;
    if (hit & kPadTriangle) return g.common ? void(g.all = KeyMap()) : g.mine.reset();
    const unsigned k = g.key[g.cursor], by = hit & kPadLeft ? kButtons - 1 : 1;
    const unsigned now = g.common ? g.all.slot[k] : g.mine.slot(k, pckeys_map()), next = hit & kPadSquare ? 0 : (now + by) % kButtons;
    if (g.common) g.all.assign(k, next);
    else g.mine.set(k, next, pckeys_map());
}
bool on_opener() { return g.count && g.key[g.cursor] == kOpener; }
void put_combo(const Combo& c) { g.saved = save_combo(g.owner, c), g.failed = !g.saved; }
void ask_for(Ask what, bool let_go) { g.ask = what, g.ready = let_go, g.best = 0; }
const char* alone(const char* shown) { return strchr(shown, '+') ? strchr(shown, '+') + 1 : shown; }
void name_key(unsigned k, char* out, size_t room) {
    if (k >= kPad) return void(snprintf(out, room, "Pad %s", alone(pckey_usual(static_cast<int>(k - kPad)).shown)));
    for (unsigned i = 0; i < KeyMap::kCount; i++)
        if (kBase[i] == k) return void(snprintf(out, room, "%s", pckey_usual(static_cast<int>(i)).name));
    if (k >= 0x7C && k <= 0x87) return void(snprintf(out, room, "F%u", k - 0x6F));
    keyask_name(k, out, static_cast<uint32_t>(room));
}
}

void keys_page_open(const ListedMod* mod) {
    g = Page();
    g.open = true, g.common = !mod;
    if (!mod) {
        g.all = pckeys_map();
        for (unsigned i = 0; i < KeyMap::kCount; i++) g.key[g.count++] = static_cast<uint16_t>(i);
        return;
    }
    snprintf(g.name, sizeof g.name, "%s", mod->name);
    if (!(g.owner = of_mod(*mod))) return;
    g.before = g.mine = g.owner->map;
    g.key[g.count++] = kOpener;
    list_keys();
}
bool keys_page_is_open() { return g.open; }
void keys_page_close() { g.open = false, g.ask = Ask::No; }
bool keys_page_hears() { return g.open && g.ask != Ask::No; }
void keys_page_hear(uint32_t held) {
    if (!keys_page_hears()) return;
    if (!g.ready) return void(g.ready = !held);
    if (__builtin_popcount(held) > __builtin_popcount(g.best)) g.best = held;
    if (held || !g.best) return;
    const uint32_t chosen = g.best;
    g.few = false;
    if (chosen == kPadCircle) return ask_for(Ask::No, true);
    if (__builtin_popcount(chosen) < 2) return g.few = true, ask_for(g.ask, true);
    if (g.ask == Ask::Old) return g.combo.from = chosen, ask_for(Ask::New, true);
    g.combo.to = chosen, ask_for(Ask::No, true);
    put_combo(combo_valid(g.combo) ? g.combo : Combo());
}
void keys_page_step(uint32_t hit) {
    if (hit & kPadCircle) return void(g.open = false);
    if (!g.count) return;
    if (hit & kPadUp) g.cursor = (g.cursor + g.count - 1) % g.count;
    if (hit & kPadDown) g.cursor = (g.cursor + 1) % g.count;
    if (hit & kPadL1) g.cursor = g.cursor >= kRows ? g.cursor - kRows : 0;
    if (hit & kPadR1) g.cursor = g.cursor + kRows < g.count ? g.cursor + kRows : g.count - 1;
    if (g.cursor < g.top) g.top = g.cursor;
    if (g.cursor >= g.top + kRows) g.top = g.cursor - kRows + 1;
    if (on_opener()) {
        if (hit & kPadCross) g.saved = g.failed = g.few = false, g.combo = Combo(), ask_for(Ask::Old, false);
        else if (hit & kPadSquare) put_combo(Combo());
        return;
    }
    if (hit & kPadCross) save_it();
    else if (hit & (kPadLeft | kPadRight | kPadSquare | kPadTriangle)) change(hit);
}
namespace {
void show_opener(KeysRow* r) {
    const Combo& c = g.owner->combo;
    char from[40], to[40];
    snprintf(r->key, sizeof r->key, "Buttons that open it");
    combo_text(c.from, from, sizeof from), combo_text(c.to, to, sizeof to);
    if (c.any()) snprintf(r->button, sizeof r->button, "%s (was %s)", to, from);
    else snprintf(r->button, sizeof r->button, "As usual");
}
}
void keys_page_view(KeysView* out) {
    *out = KeysView();
    snprintf(out->title, sizeof out->title, "%s", g.common ? "Keys of every mod" : g.name);
    out->bad = g.failed || !g.count;
    snprintf(out->note, sizeof out->note, "%s", !g.count ? "These keys can't be changed: there is no way to tell this mod from another." : g.failed ? "It could not be saved. Try again." :
             g.saved ? "Saved." : dirty() ? "Not saved yet: press X to save." : g.common ? "What you press with the touchpad held. Touch+Options is always H." : "Only for this mod. The keys it uses are marked with *.");
    if (on_opener() && !g.failed && !g.saved && !dirty()) snprintf(out->note, sizeof out->note, "%s", "If this mod opens with two or more buttons, you can change them here.");
    if (g.ask != Ask::No)
        snprintf(out->note, sizeof out->note, "%s%s", g.few ? "It takes two or more at once. " : "",
                 g.ask == Ask::Old ? "Press together the buttons that open it NOW, then let go. O: cancel." : "Good. Press together the NEW ones, then let go. O: cancel.");
    out->opener = on_opener();
    out->first = g.top, out->count = g.count;
    for (int i = g.top; i < g.count && out->rows < kRows; i++) {
        KeysRow& r = out->row[out->rows++];
        if (g.key[i] == kOpener) { r.chosen = i == g.cursor, show_opener(&r); continue; }
        const unsigned k = g.key[i], v = g.common ? g.all.slot[k] : g.mine.slot(k, pckeys_map());
        const bool pad = !g.common && k >= kPad;
        r.chosen = i == g.cursor, r.asked = !g.common && g.owner->asked.direct(k) != kSame;
        name_key(g.common ? kBase[k] : k, r.key, sizeof r.key);
        const char* const shown = v ? pckey_usual(static_cast<int>(v) - 1).shown : "";
        const int by_itself = !g.common && !v && !pad && g.mine.direct(k) == kSame ? pckey_index(k) : -1;
        snprintf(r.button, sizeof r.button, "%s", v ? (pad ? alone(shown) : shown) : by_itself >= 0 ? pckey(by_itself).shown : !g.common && g.mine.direct(k) == kSame ? "As usual" : "None");
    }
}

}
