// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
// Based on ViceHook (MIT). See THIRD-PARTY.md.
#include "../../host/core/menuhooks.h"
#include "../../host/ui/decor.h"
#include "../../host/ui/pad.h"
#include "../rt/pause_row.h"
#include "gone.h"
#include "guard.h"
#include "host_api.h"
#include "labels.h"
#include "pc_menu.h"
#include "thread.h"
#include "vicehook.h"
#include "vicehook_hud.h"

namespace vp {
namespace pe {
namespace {

using Picked = MsFn<void, int, void*>;
constexpr int kRows = kModRows - 1, kSettingsRow = kRows, kTabs = 4, kSettings = 16;
constexpr size_t kRowLabel = 127, kRowText = 511, kSetLabel = 63;

struct PauseRow { int id, opened; uint32_t owner; Picked fn; void* ctx; bool named, up; char label[kRowLabel + 1], text[kRowText + 1]; };
struct Tab { int id; uint32_t owner; char label[kSetLabel + 1]; };
struct Setting { int id, tab; uint32_t owner; Picked fn; void* ctx; char label[kSetLabel + 1]; };
PauseRow g_rows[kRows];
Tab g_tabs[kTabs];
Setting g_settings[kSettings];
int g_tab_count, g_setting_count, g_next = 1;
bool g_started, g_settings_named;

uint32_t mod_now() { return who() & 0xff; }
PauseRow* row_of(int id) {
    for (PauseRow& r : g_rows)
        if (id && r.id == id) return &r;
    return nullptr;
}
int tab_at(int id) {
    for (int i = 0; id && i < g_tab_count; i++)
        if (g_tabs[i].id == id) return i;
    return -1;
}
int setting_at(int id) {
    for (int i = 0; id && i < g_setting_count; i++)
        if (g_settings[i].id == id) return i;
    return -1;
}
void call(Picked fn, int id, void* ctx) {
    if (!fn || !thread_enter(thread_game())) return;
    const Inside in(guard_at(fn), VP_DOES_KEY);
    fn(id, ctx);
}

constexpr float kLeft = 0.25f, kTop = 0.2f, kWide = 0.5f, kHigh = 0.6f, kIn = 0.02f, kLine = 0.044f, kList = 0.09f;
constexpr int kSeen = static_cast<int>((kHigh - kList - 0.05f) / kLine), kGone = 30;
constexpr uint32_t kPanel = 0x0A0C12F4, kGold = 0xFFD27AFF, kText = 0xC8CCD6FF, kOver = 0xFFFFFFE6, kInk = 0x101216FF, kDark = 0x00000099;
uint32_t g_before;
uint32_t fresh_buttons() {
    const uint32_t now = host_own_pad(), fresh = now & ~g_before;
    return g_before = now, fresh;
}
ui::TextStyle style(float size, uint32_t rgba, int fit) {
    ui::TextStyle s = {};
    s.size = sizeof s, s.text_size = size, s.rgba = rgba, s.fit = fit;
    return s;
}
void draw_frame(const char* heading, const char* keys) {
    host_rect(0.f, 0.f, 1.f, 1.f, kDark);
    ui::decor_gradient(kLeft, kTop, kWide, kHigh, kPanel, kPanel, false, 0.012f, 0.f);
    ui::text_drawn(heading, kLeft + kIn, kTop + 0.022f, kWide - 2 * kIn, 0.05f, style(0.034f, kGold, ui::kFitShrink));
    host_text(keys, kLeft + kIn, kTop + kHigh - 0.036f, 0.02f, kText, 0);
}
template <class Turn> void page(Turn turn) {
    g_before = ~0u;
    for (int away = 0; away < kGone; host_wait(0)) {
        away = host_in_pause() ? 0 : away + 1;
        host_hide_pad(~0u);
        if (!turn(fresh_buttons())) return;
    }
}
void text_page(PauseRow* row) {
    const int id = row->id;
    row->up = true;
    page([&](uint32_t fresh) {
        if (row->id != id || (fresh & (kPadCircle | kPadCross))) return false;
        draw_frame(row->label, "Circle: back");
        ui::text_drawn(row->text, kLeft + kIn, kTop + kList, kWide - 2 * kIn, kHigh - kList - 0.05f, style(0.024f, kText, ui::kFitWrap));
        return true;
    });
    if (row->id == id) row->up = false;
}
struct Line { const char* label; int setting; };
int lines(Line* out) {
    int n = 0;
    for (int t = 0; t < g_tab_count; t++) {
        bool named = false;
        for (int i = 0; i < g_setting_count; i++) {
            if (g_settings[i].tab != g_tabs[t].id) continue;
            if (!named) named = true, out[n++] = {g_tabs[t].label, -1};
            out[n++] = {g_settings[i].label, i};
        }
    }
    return n;
}
void settings_page() {
    int at = 1, top = 0;
    page([&](uint32_t fresh) {
        Line line[kTabs + kSettings];
        int n = lines(line);
        if (!n || (fresh & kPadCircle)) return false;
        const int step = fresh & kPadDown ? 1 : fresh & kPadUp ? -1 : 0;
        if (at >= n) at = n - 1;
        for (int i = 0; i < n && (step || line[at].setting < 0); i++) {
            at = (at + (step ? step : 1) + n) % n;
            if (line[at].setting >= 0) break;
        }
        if (fresh & kPadCross) {
            const Setting s = g_settings[line[at].setting];
            call(s.fn, s.id, s.ctx);
            n = lines(line);
            if (at >= n) return n > 0;
        }
        if (at < top) top = at;
        if (at >= top + kSeen) top = at - kSeen + 1;
        if (at == 1) top = 0;
        draw_frame("Mod settings", "X: choose    Circle: back");
        for (int i = top; i < n && i < top + kSeen; i++) {
            const float y = kTop + kList + kLine * static_cast<float>(i - top);
            if (i == at) ui::decor_gradient(kLeft + 0.012f, y, kWide - 0.024f, kLine - 0.005f, kOver, kOver, false, 0.006f, 0.f);
            ui::text_drawn(line[i].label, kLeft + kIn, y + 0.01f, kWide - 2 * kIn, kLine - 0.012f, style(0.022f, line[i].setting < 0 ? kGold : i == at ? kInk : kText, ui::kFitShrink));
        }
        return true;
    });
}

void pick(int slot) {
    if (slot == kSettingsRow) return settings_page();
    PauseRow& r = g_rows[slot];
    const int id = r.id;
    if (!id) return;
    r.opened++;
    call(r.fn, id, r.ctx);
    if (r.id == id) text_page(&r);
}
void names() {
    for (int i = 0; i < kRows; i++) {
        PauseRow& r = g_rows[i];
        if (r.id && !r.named) r.named = label_set(row_hash(pc_menu_mod_label(i)), r.label), pc_menu_mod_row(i, r.named);
    }
    const bool any = g_setting_count > 0;
    if (any && !g_settings_named) g_settings_named = label_set(row_hash(pc_menu_mod_label(kSettingsRow)), "Mod settings");
    pc_menu_mod_row(kSettingsRow, any && g_settings_named);
}
void run() {
    for (;; host_wait(0)) {
        const uint32_t picked = pc_menu_mod_picked();
        if (!picked) continue;
        for (int i = 0; i < kModRows; i++)
            if (picked >> i & 1) pick(i);
        for (int i = 0; i < kGone && host_own_pad(); i++) host_hide_pad(~0u), host_wait(0);
        host_own_page(false);
    }
}
bool started() { return g_started || (g_started = host_start_script(&run, true)); }
void every_frame() {
    if (g_started) names();
}

int row_add(const char* label, const char* text, Picked fn, void* ctx) {
    const bool good = hud_plain(label, kRowLabel, false) && (!text || !*text || hud_plain(text, kRowText, false));
    if (!good || !tick_thread() || !menuhooks_known() || !started()) return 0;
    for (PauseRow& r : g_rows) {
        if (r.id) continue;
        r = {g_next++, 0, fn ? guard_at(fn) : mod_now(), fn, ctx, false, false, {}, {}};
        strcpy(r.label, label), strcpy(r.text, text ? text : "");
        return names(), logf("[menu] fila de un mod: %s", label), r.id;
    }
    return logf("[menu] no caben mas filas de mods: %s", label), 0;
}
void row_drop(PauseRow& r) {
    const int slot = static_cast<int>(&r - g_rows);
    pc_menu_mod_row(slot, false), label_clear(row_hash(pc_menu_mod_label(slot)));
    r = {};
}
int row_remove(int id) {
    PauseRow* const r = tick_thread() ? row_of(id) : nullptr;
    return r ? row_drop(*r), 1 : 0;
}
struct RowInfo { int ready, listed, focused, opened, page; };
int row_info(int id, RowInfo* out) {
    const PauseRow* const r = row_of(id);
    if (!r || !out) return 0;
    *out = {pc_menu_on(), pc_menu_mod_listed(static_cast<int>(r - g_rows)), r->up, r->opened, r->up};
    return 1;
}

int section_add(const char* label) {
    if (!hud_plain(label, kSetLabel, false) || !tick_thread() || !menuhooks_known() || g_tab_count == kTabs) return 0;
    Tab& t = g_tabs[g_tab_count++];
    t = {g_next++, mod_now(), {}};
    return strcpy(t.label, label), t.id;
}
void setting_drop(int at) {
    memmove(&g_settings[at], &g_settings[at + 1], static_cast<size_t>(--g_setting_count - at) * sizeof(Setting));
}
void section_drop(int at) {
    for (int i = g_setting_count; i-- > 0;)
        if (g_settings[i].tab == g_tabs[at].id) setting_drop(i);
    memmove(&g_tabs[at], &g_tabs[at + 1], static_cast<size_t>(--g_tab_count - at) * sizeof(Tab));
}
int section_remove(int id) {
    const int at = tick_thread() ? tab_at(id) : -1;
    return at >= 0 ? section_drop(at), 1 : 0;
}
int setting_add(int tab, const char* label, Picked fn, void* ctx) {
    if (!tick_thread() || tab_at(tab) < 0 || !hud_plain(label, kSetLabel, false) || g_setting_count == kSettings || !started()) return 0;
    Setting& s = g_settings[g_setting_count++];
    s = {g_next++, tab, fn ? guard_at(fn) : mod_now(), fn, ctx, {}};
    return strcpy(s.label, label), names(), s.id;
}
int setting_remove(int id) {
    const int at = tick_thread() ? setting_at(id) : -1;
    return at >= 0 ? setting_drop(at), 1 : 0;
}

const Row kTable[] = {
    VP_ROW_AS("pauseRowAdd", row_add), VP_ROW_AS("pauseRowRemove", row_remove), VP_ROW_AS("pauseRowInfo", row_info),
    VP_ROW_AS("settingsSectionAdd", section_add), VP_ROW_AS("settingsSectionRemove", section_remove),
    VP_ROW_AS("settingsRowAdd", setting_add), VP_ROW_AS("settingsRowRemove", setting_remove),
};
bool can(const char*) { return menuhooks_known() && labels_ready() != Labels::Never; }

}

void rows_forget(const Gone& g) {
    const uint32_t mod = guard_at(g.base);
    if (!mod) return;
    for (PauseRow& r : g_rows)
        if (r.id && r.owner == mod) row_drop(r);
    for (int i = g_setting_count; i-- > 0;)
        if (g_settings[i].owner == mod) setting_drop(i);
    for (int i = g_tab_count; i-- > 0;)
        if (g_tabs[i].owner == mod) section_drop(i);
}

const Family kRowsFamily = {table_of(kTable), &can, &every_frame};

}
}
