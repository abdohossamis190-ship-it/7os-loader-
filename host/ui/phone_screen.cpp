#include "phone_screen.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "overlay.h"
#include "page_sheet.h"
#include "phone.h"
#include "phone_ids.h"
#include "game_clock.h"
#include "ui.h"
#include "ui_natives.h"
#include "ui_pass.h"

namespace vp {
namespace ui {
namespace {

constexpr int32_t kFirstId = 3;
constexpr uint32_t kMaxFixed = 64;
constexpr uint32_t kMaxExtra = 256;
constexpr uint32_t kMaxGroups = 4096;
constexpr int kGroupSlots = 16;
constexpr uint8_t kEmptySlot = 0x80;
constexpr uint64_t kFixedStride = 0x90;
constexpr uint64_t kViewStride = 0x80;
constexpr uint64_t kRowOfFour = 0x210, kRowOfOne = 0x88;
constexpr uint64_t kLowestPointer = 1u << 16;
constexpr uint64_t kUserEnd = 1ull << 47;
constexpr uint8_t kNotReady = 0xc;
constexpr uint16_t kNoIndex = 0xffff;
constexpr uint16_t kPhoneW = 512, kPhoneH = 1024;
constexpr uint32_t kPhoneNames[] = {joaat("le_screen_b_smartphone_01a"), joaat("le_screen_b_smartphone_04a"),
                                    joaat("le_screen_b_smartphone_10a")};

constexpr uint32_t kPanelAfter = 45;
// GTA's default script render target is 1; target 0 leaves the script renderer detached.
constexpr int32_t kDefaultRenderTarget = 1;
constexpr float kPhoneAspect = static_cast<float>(kPhoneW) / kPhoneH;

struct View {
    uint8_t unknown[8];
    uint32_t name;
    uint8_t unknown2[0x44];
    uint64_t target;
    uint8_t unknown3[0x12];
    uint16_t index;
    uint8_t unknown4;
    uint8_t flags;
    uint8_t unknown5[0x12];
};
static_assert(sizeof(View) == kViewStride && offsetof(View, target) == 0x50 && offsetof(View, index) == 0x6a &&
              offsetof(View, flags) == 0x6d, "forma leida en el codigo del juego");

struct TableHead { uint32_t groups, used; uint64_t data; };

ScreenTables g_tables;
void (*g_log)(const char*);
int g_shown;
uint32_t g_shown_app;
PhoneTarget g_last;
bool g_listed;
uint32_t g_missing;
int32_t g_diag_target = -1;
bool g_diag_pass = false, g_diag_render = false;
int g_diag_layer = -1;
struct PhoneRenderStats {
    uint64_t paints, target_found, target_missing, render_success, render_failure, fallback_frames;
};
PhoneRenderStats g_render_stats;
uint32_t g_stats_report_age;
uint64_t g_slow_paints;
uint32_t g_slowest_paint_ms;
struct PaintTimer {
    uint32_t began = clock_ms();
    ~PaintTimer() {
        const uint32_t elapsed = clock_ms() - began;
        if (elapsed < 8) return;
        ++g_slow_paints;
        if (elapsed > g_slowest_paint_ms) g_slowest_paint_ms = elapsed;
        if (g_log && (g_slow_paints == 1 || g_slow_paints % 60 == 0)) {
            char line[128];
            snprintf(line, sizeof line, "diag: slow phone render %u ms (count=%llu max=%u ms)",
                     elapsed, static_cast<unsigned long long>(g_slow_paints), g_slowest_paint_ms);
            g_log(line);
        }
    }
};

template <typename T> T at(uint64_t p) {
    T v;
    memcpy(&v, reinterpret_cast<const void*>(p), sizeof v);
    return v;
}
bool plausible(uint64_t p) { return p >= kLowestPointer && p < kUserEnd && p % 8 == 0; }

struct Found { uint64_t target; int32_t id; uint16_t w, h; uint32_t name; uint64_t model; };
using Visit = void (*)(const Found& f, void* user);

void visit_view(uint64_t p, uint32_t name, uint64_t model, int32_t first_id, Visit visit, void* user) {
    const View v = at<View>(p);
    if ((v.flags & kNotReady) || !plausible(v.target)) return;
    const uint64_t texture = at<uint64_t>(v.target + 8);
    if (!plausible(texture)) return;
    visit({v.target, first_id, at<uint16_t>(texture + 0x38), at<uint16_t>(texture + 0x3a), name ? name : v.name, model}, user);
}

void visit_table(uint64_t head, int views, uint64_t row, int32_t base, Visit visit, void* user) {
    const TableHead t = at<TableHead>(head);
    if (t.groups == 0 || t.groups > kMaxGroups || !plausible(t.data)) return;
    const uint64_t group = kGroupSlots * (1 + row);
    for (uint32_t g = 0; g < t.groups; g++) {
        const uint64_t at_group = t.data + g * group;
        for (int s = 0; s < kGroupSlots; s++) {
            if (at<uint8_t>(at_group + static_cast<uint64_t>(s)) == kEmptySlot) continue;
            const uint64_t p = at_group + kGroupSlots + static_cast<uint64_t>(s) * row;
            for (int k = 0; k < views; k++) {
                const uint64_t view = p + 8 + static_cast<uint64_t>(k) * kViewStride;
                if (at<uint16_t>(view + offsetof(View, index)) == kNoIndex) continue;
                const int16_t id = static_cast<int16_t>(base + at<uint16_t>(view + offsetof(View, index)));
                visit_view(view, 0, at<uint64_t>(p), id + k, visit, user);
            }
        }
    }
}

void visit_all(Visit visit, void* user) {
    const uint32_t fixed = at<uint32_t>(g_tables.fixed_count);
    if (fixed > kMaxFixed) return;
    for (uint32_t i = 0; i < fixed; i++) {
        const uint64_t p = g_tables.fixed + i * kFixedStride;
        const uint32_t name = at<uint32_t>(p);
        if (name) visit_view(p + 8, name, 0, kFirstId + static_cast<int32_t>(i), visit, user);
    }
    const int32_t base = static_cast<int32_t>(fixed) + kFirstId;
    visit_table(g_tables.by_model, 4, kRowOfFour, base, visit, user);
    visit_table(g_tables.by_entity, 4, kRowOfFour, base, visit, user);
    visit_table(g_tables.single, 1, kRowOfOne, base, visit, user);
    const uint32_t extra = at<uint32_t>(g_tables.extra_count);
    for (uint32_t i = 0; i < extra && extra <= kMaxExtra; i++) {
        const uint64_t p = g_tables.extra + i * kViewStride;
        if (at<uint16_t>(p + offsetof(View, index)) == kNoIndex) continue;
        visit_view(p, 0, 0, static_cast<int16_t>(base + at<uint16_t>(p + offsetof(View, index))), visit, user);
    }
}

void locked_visit(Visit visit, void* user) {
    using LockFn = void (*)(uint64_t);
    if (!g_tables.fixed || !g_tables.take || !g_tables.release) return;
    reinterpret_cast<LockFn>(g_tables.take)(g_tables.lock);
    visit_all(visit, user);
    reinterpret_cast<LockFn>(g_tables.release)(g_tables.lock);
}

void pick(const Found& f, void* user) {
    PhoneTarget* best = static_cast<PhoneTarget*>(user);
    bool named = false;
    for (uint32_t n : kPhoneNames) named = named || f.name == n;
    for (uint64_t m : kPhoneModels) named = named || f.model == m;
    if (f.id < kFirstId || best->by_name || (!named && (best->id || f.w != kPhoneW || f.h != kPhoneH))) return;
    *best = {f.id, f.w, f.h, named};
}

struct ById { int32_t id; uint64_t target; };
void match_id(const Found& f, void* user) {
    ById* want = static_cast<ById*>(user);
    if (f.id == want->id) want->target = f.target;
}

void list_one(const Found& f, void*) {
    char line[128];
    snprintf(line, sizeof line, "movil:   textura %d: %ux%u nombre %u modelo %u:%u", f.id, unsigned{f.w}, unsigned{f.h}, f.name,
             static_cast<uint32_t>(f.model >> 32), static_cast<uint32_t>(f.model));
    g_log(line);
}

void report(const PhoneTarget& t) {
    if (!g_log || (t.id == g_last.id && g_listed)) return;
    char line[96];
    if (t.id) snprintf(line, sizeof line, "movil: su textura es la %d (%ux%u, %s)", t.id, unsigned{t.w}, unsigned{t.h}, t.by_name ? "nombre" : "tamano");
    else snprintf(line, sizeof line, "movil: no encuentro su textura");
    g_log(line);
    if (!g_listed) locked_visit(list_one, nullptr);
    g_listed = true;
}

void emit_phone(const Elem& e, void* user) {
    const PhoneTarget& t = *static_cast<const PhoneTarget*>(user);
    ui_paint_elem(e, {t.w, t.h});
}

float panel_width(const PhoneView& v, ScreenSize px) { return v.height * kPhoneAspect * static_cast<float>(px.h) / static_cast<float>(px.w); }

void emit_panel(const Elem& e, void*) {
    const ScreenSize px = screen_size();
    const PhoneView v = vp_phone_view;
    const float w = panel_width(v, px);
    Elem at_panel = e;
    at_panel.x = v.right - w + e.x * w;
    at_panel.y = v.top + e.y * v.height;
    at_panel.w = e.w * w;
    at_panel.h = e.h * v.height;
    at_panel.scale = e.scale * v.height;
    ui_paint_elem(at_panel, px);
}

void draw_page(float x, float y, float w, float h) {
    for (int half = 0; half < 2; half++) {
        uint64_t a[kSpriteArgc];
        sprite_rect_args(page_sheet_half(half), x, y + h * 0.5f * static_cast<float>(half), w, h * 0.5f, 255, 255, 255, 255, a);
        nat_call(Nat::SpriteDict, a, kSpriteArgc, nullptr);
    }
}

bool set_target(int32_t id) {
    const uint64_t cell[1] = {cell_i(id)};
    return nat_call(Nat::SetRenderTarget, cell, 1, nullptr) == CallStatus::Ok;
}

}

PhoneView vp_phone_view = {0, 0.96f, 0.30f, 0.62f};

void phone_screen_install(const ScreenTables& t, void (*log)(const char*)) {
    g_tables = t;
    g_log = log;
}

bool phone_screen_show(int layer) {
    if (layer != 0 && !layer_exists(layer)) return false;
    vp::phone_open();
    g_shown = layer;
    g_shown_app = layer ? vp::phone_current_app() : 0;
    return true;
}

void phone_screen_remove_app(uint32_t app_id) {
    if (!app_id || g_shown_app != app_id) return;
    if (g_shown > 0 && layer_exists(g_shown)) layer_free(g_shown);
    g_shown = 0;
    g_shown_app = 0;
}

PhoneTarget phone_screen_find() {
    PhoneTarget t{};
    locked_visit(pick, &t);
    return t;
}

uint64_t phone_screen_view(int32_t id) {
    ById want{id, 0};
    locked_visit(match_id, &want);
    return want.target;
}

PhoneTarget phone_screen_last() { return g_last; }

void phone_screen_paint() {
    const PaintTimer timer;
    ++g_render_stats.paints;
    const bool open = vp::phone_open();
    const bool page = open && page_sheet_sync();
    const bool layer = g_shown && layer_exists(g_shown);
    // The game closes its handset UI while transitioning into a selected
    // phone app. Keep rendering an active app layer into the phone texture
    // during that transition instead of dropping it with the home UI.
    if (!open && !layer) {
        ui_pass_repeat(0);
        return;
    }
    if (!page && !layer) {
        ui_pass_repeat(0);
        return;
    }
    // The UI-pass hook is an optimization for drawing after the game's
    // phone pass. It is not a prerequisite for drawing into the phone's
    // render target during our own paint callback. On builds where the pass
    // hook cannot be installed, still try the actual phone target before
    // falling back to the desktop-side diagnostic panel.
    const bool repeat_pass = ui_pass_ready() && !vp_phone_view.panel;
    PhoneTarget t = phone_screen_find();
    if (t.id) ++g_render_stats.target_found;
    else ++g_render_stats.target_missing;
    report(t);
    g_last = t;
    ui_pass_repeat(repeat_pass ? t.id : 0);
    ui_paint_begin();
    const bool phone_target = t.id && !vp_phone_view.panel && set_target(t.id);
    if (phone_target) ++g_render_stats.render_success;
    else if (t.id && !vp_phone_view.panel) ++g_render_stats.render_failure;
    // Count failed render-target attempts, not just missing target IDs. A
    // target can be discovered but still reject SetRenderTarget; in that
    // case keep the app visible in the diagnostic panel instead of silently
    // losing it after the handset closes.
    g_missing = phone_target ? 0 : g_missing + 1;
    const int layer_id = layer ? g_shown : 0;
    if (g_log && (g_diag_target != t.id || g_diag_pass != repeat_pass ||
                  g_diag_render != phone_target || g_diag_layer != layer_id)) {
        char line[160];
        snprintf(line, sizeof line,
                 "diag: phone target=%d size=%ux%u pass_hook=%u render_target=%u layer=%d fallback=%u",
                 t.id, unsigned{t.w}, unsigned{t.h}, repeat_pass ? 1u : 0u,
                 phone_target ? 1u : 0u, layer_id, phone_target ? 0u : 1u);
        g_log(line);
        g_diag_target = t.id;
        g_diag_pass = repeat_pass;
        g_diag_render = phone_target;
        g_diag_layer = layer_id;
    }
    if (phone_target) {
        if (page) draw_page(0.f, 0.f, 1.f, 1.f);
        if (layer) layer_each(g_shown, static_cast<float>(t.w) / static_cast<float>(t.h), emit_phone, &t);
        set_target(kDefaultRenderTarget);
    } else if (open && layer && (!repeat_pass || g_missing > kPanelAfter)) {
        // The fallback panel is only for a visible handset. Drawing it after
        // the game closes the phone leaves the app stuck on the right side
        // of the gameplay screen when the phone render target is unavailable.
        ++g_render_stats.fallback_frames;
        const PhoneView v = vp_phone_view;
        const float w = panel_width(v, screen_size());
        if (page) draw_page(v.right - w, v.top, w, v.height);
        if (layer) layer_each(g_shown, kPhoneAspect, emit_panel, nullptr);
    }
    if (++g_stats_report_age >= 300) {
        g_stats_report_age = 0;
        if (g_log && (g_render_stats.target_missing || g_render_stats.render_failure)) {
            char line[192];
            snprintf(line, sizeof line,
                     "diag: phone render totals paints=%llu targets=%llu missing=%llu render_fail=%llu fallback=%llu",
                     static_cast<unsigned long long>(g_render_stats.paints),
                     static_cast<unsigned long long>(g_render_stats.target_found),
                     static_cast<unsigned long long>(g_render_stats.target_missing),
                     static_cast<unsigned long long>(g_render_stats.render_failure),
                     static_cast<unsigned long long>(g_render_stats.fallback_frames));
            g_log(line);
        }
    }
}

void phone_screen_reset() {
    g_tables = ScreenTables{};
    g_missing = 0;
    g_log = nullptr;
    g_shown = 0;
    g_shown_app = 0;
    g_last = PhoneTarget{};
    g_listed = false;
    g_diag_target = -1;
    g_diag_pass = g_diag_render = false;
    g_diag_layer = -1;
    g_render_stats = PhoneRenderStats{};
    g_stats_report_age = 0;
    g_slow_paints = 0;
    g_slowest_paint_ms = 0;
}

}
}
