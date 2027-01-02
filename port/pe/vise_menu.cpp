#include "vise_menu.h"

#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>

#include "abi.h"
#include "host_api.h"
#include "../../host/ui/pad.h"
#include "vise_abi.h"
#include "../../host/ui/screen.h"
#include "win.h"

namespace vp {
namespace pe {
namespace {

using Handle = uint64_t;
using ActionFn = VISE_CALL void (*)(void*);
using IntFn = VISE_CALL void (*)(void*, int32_t);
using FloatFn = VISE_CALL void (*)(void*, float);

MenuPage* g_pages[kMenuPages];
MenuRow* g_rows[kMenuRows];
int g_page_count, g_row_count;
Handle g_last;
uint32_t g_version;
bool g_open;
Handle g_view_page;
int g_cursor, g_top;
uint32_t g_last_pad;

constexpr float kMenuX = 0.045f, kMenuY = 0.085f, kMenuW = 0.315f;
constexpr float kTitleH = 0.047f, kRowH = 0.0365f, kTextScale = 0.345f;
constexpr int kVisibleRows = 8;
constexpr uint32_t kBg = 0x090D19F0, kTitleBg = 0xB91E68F2;
constexpr uint32_t kCounterBg = 0x7A1248E8;
constexpr uint32_t kSelected = 0xF2F4FFFF, kText = 0xF4F6FFFF;
constexpr uint32_t kSelectedText = 0x111827FF, kBorder = 0xE34B91FF;

bool plain(unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-' || c == '.'; }
bool clean_id(const char* from, char (&out)[kMenuId]) {
    size_t n = 0;
    for (; *from && n < kMenuId - 1; from++)
        if (plain(static_cast<unsigned char>(*from))) out[n++] = *from;
    return out[n] = '\0', n > 0;
}
bool clean(const char* from, char* out, size_t room) {
    size_t n = 0;
    for (; *from && n < room - 1; from++) {
        const unsigned char c = static_cast<unsigned char>(*from);
        if (c >= 0x20 && c != 0x7F && (n || c != ' ')) out[n++] = *from;
    }
    if (*from) while (n && (static_cast<unsigned char>(*from) & 0xC0) == 0x80) from--, n--;
    while (n && out[n - 1] == ' ') n--;
    return out[n] = '\0', n > 0;
}
double within(const MenuRow& r, double v) { return v < r.least ? r.least : v > r.most ? r.most : v; }

MenuPage** page_named(const char* id) {
    for (int i = 0; i < g_page_count; i++)
        if (!strcmp(g_pages[i]->id, id)) return &g_pages[i];
    return nullptr;
}
MenuRow* row_of(Handle h) {
    for (int i = 0; i < g_row_count; i++)
        if (g_rows[i]->handle == h) return g_rows[i];
    return nullptr;
}
template <class F> void drop_rows(const F& goes) {
    int kept = 0;
    for (int i = 0; i < g_row_count; i++) {
        if (goes(*g_rows[i])) free(g_rows[i]->options), free(g_rows[i]);
        else g_rows[kept++] = g_rows[i];
    }
    if (kept != g_row_count) g_version++;
    g_row_count = kept;
}
void drop_page(int at) {
    drop_rows([&](const MenuRow& r) { return !strcmp(r.page, g_pages[at]->id); });
    if (g_view_page == g_pages[at]->handle) g_view_page = 0, g_cursor = g_top = 0;
    free(g_pages[at]);
    memmove(g_pages + at, g_pages + at + 1, static_cast<size_t>(--g_page_count - at) * sizeof g_pages[0]);
    g_version++;
}

VISE_CALL vise_status_t register_submenu(const char* id, const char* title, const char* about, Handle* out) {
    MenuPage made = {};
    if (out) *out = 0;
    if (!id || !title || !out || !clean_id(id, made.id) || !clean(title, made.title, sizeof made.title)) return VISE_ERR_INVALID_ARG;
    clean(about ? about : "", made.about, sizeof made.about);
    const Module* const m = module_at(__builtin_return_address(0));
    made.owner = m ? m->base : nullptr;
    MenuPage** at = page_named(made.id);
    if (at) {
        if (g_view_page == (*at)->handle) g_view_page = 0, g_cursor = g_top = 0;
        drop_rows([&](const MenuRow& r) { return !strcmp(r.page, made.id); });
    }
    else if (g_page_count < kMenuPages && (g_pages[g_page_count] = static_cast<MenuPage*>(malloc(sizeof made)))) at = &g_pages[g_page_count++];
    if (!at) return VISE_ERR_OUT_OF_MEMORY;
    *out = made.handle = ++g_last;
    **at = made;
    logf("[vise] %s: pagina %s en el menu", m ? m->name : "?", made.title);
    return g_version++, VISE_OK;
}
VISE_CALL vise_status_t unregister_submenu(Handle h) {
    if (!h) return VISE_ERR_INVALID_ARG;
    for (int i = 0; i < g_page_count; i++)
        if (g_pages[i]->handle == h) return drop_page(i), VISE_OK;
    return VISE_ERR_NOT_FOUND;
}

vise_status_t add(MenuRow& r, const char* page, const char* label, const char* about, const void* caller, Handle* out) {
    if (!out || !label || (page && *page && !clean_id(page, r.page)) || !clean(label, r.label, sizeof r.label)) return VISE_ERR_INVALID_ARG;
    if (r.page[0] && !page_named(r.page)) return VISE_ERR_NOT_FOUND;
    MenuRow* const made = g_row_count < kMenuRows ? static_cast<MenuRow*>(malloc(sizeof r)) : nullptr;
    if (!made) return VISE_ERR_OUT_OF_MEMORY;
    clean(about ? about : "", r.about, sizeof r.about);
    const Module* const m = module_at(caller);
    r.owner = m ? m->base : nullptr;
    *out = r.handle = ++g_last;
    *(g_rows[g_row_count++] = made) = r;
    return g_version++, VISE_OK;
}
vise_status_t add_value(MenuRow r, const char* page, const char* label, const char* about, const void* caller, Handle* out) {
    if (out) *out = 0;
    if (!r.fn || !isfinite(r.value) || !isfinite(r.least) || !isfinite(r.most) || !isfinite(r.step) || r.least > r.most || r.step <= 0) return VISE_ERR_INVALID_ARG;
    r.value = within(r, r.value);
    return add(r, page, label, about, caller, out);
}
template <class F> MenuRow row(MenuKind kind, F fn, void* user, double value = 0, double least = 0, double most = 1, double step = 1) {
    MenuRow r = {};
    r.kind = kind, r.fn = reinterpret_cast<void*>(fn), r.user = user, r.value = value, r.least = least, r.most = most, r.step = step;
    return r;
}
#define CALLER __builtin_return_address(0)

VISE_CALL vise_status_t register_action(const char* page, const char* label, const char* about, ActionFn fn, void* user, Handle* out) {
    return add_value(row(MenuKind::Action, fn, user), page, label, about, CALLER, out);
}
VISE_CALL vise_status_t register_toggle(const char* page, const char* label, const char* about, int32_t on, IntFn fn, void* user, Handle* out) {
    return add_value(row(MenuKind::Toggle, fn, user, on != 0), page, label, about, CALLER, out);
}
VISE_CALL vise_status_t register_int(const char* page, const char* label, const char* about, int32_t value, int32_t least, int32_t most, int32_t step, IntFn fn,
                                     void* user, Handle* out) {
    return add_value(row(MenuKind::Int, fn, user, value, least, most, step), page, label, about, CALLER, out);
}
VISE_CALL vise_status_t register_float(const char* page, const char* label, const char* about, float value, float least, float most, float step, FloatFn fn,
                                       void* user, Handle* out) {
    return add_value(row(MenuKind::Float, fn, user, value, least, most, step), page, label, about, CALLER, out);
}
VISE_CALL vise_status_t register_list(const char* page, const char* label, const char* about, const char* const* options, uint32_t count, int32_t chosen, IntFn fn,
                                      void* user, Handle* out) {
    if (out) *out = 0;
    if (!options || !count || count > kMenuOptions) return VISE_ERR_INVALID_ARG;
    char* const texts = static_cast<char*>(calloc(count, kMenuLabel));
    if (!texts) return VISE_ERR_OUT_OF_MEMORY;
    bool good = true;
    for (uint32_t i = 0; i < count; i++) good = good && options[i] && clean(options[i], texts + i * kMenuLabel, kMenuLabel);
    MenuRow r = row(MenuKind::List, fn, user, chosen, 0, count - 1);
    r.options = texts;
    const vise_status_t s = good ? add_value(r, page, label, about, CALLER, out) : VISE_ERR_INVALID_ARG;
    if (s != VISE_OK) free(texts);
    return s;
}
VISE_CALL vise_status_t register_header(const char* page, const char* label, Handle* out) {
    if (out) *out = 0;
    MenuRow r = row(MenuKind::Header, ActionFn{}, nullptr);
    return add(r, page, label, nullptr, CALLER, out);
}
VISE_CALL vise_status_t register_info(const char* page, const char* label, const char* text, Handle* out) {
    if (out) *out = 0;
    MenuRow r = row(MenuKind::Info, ActionFn{}, nullptr);
    return add(r, page, label, text, CALLER, out);
}
#undef CALLER

VISE_CALL vise_status_t unregister_item(Handle h) {
    if (!h) return VISE_ERR_INVALID_ARG;
    if (!row_of(h)) return VISE_ERR_NOT_FOUND;
    return drop_rows([&](const MenuRow& r) { return r.handle == h; }), VISE_OK;
}

vise_status_t set(Handle h, MenuKind kind, double value) {
    MenuRow* const r = row_of(h);
    if (!h || !isfinite(value)) return VISE_ERR_INVALID_ARG;
    if (!r || r->kind != kind) return VISE_ERR_NOT_FOUND;
    value = within(*r, value);
    if (!r->due && r->value != value) r->value = value, g_version++;
    return VISE_OK;
}
VISE_CALL vise_status_t set_toggle_state(Handle h, int32_t on) { return set(h, MenuKind::Toggle, on != 0); }
VISE_CALL vise_status_t set_int(Handle h, int32_t v) { return set(h, MenuKind::Int, v); }
VISE_CALL vise_status_t set_float(Handle h, float v) { return set(h, MenuKind::Float, v); }
VISE_CALL vise_status_t set_list_index(Handle h, int32_t v) { return set(h, MenuKind::List, v); }

vise_status_t set_text(MenuRow* r, char* text, size_t room, const char* to, bool may_be_empty) {
    char now[kMenuAbout];
    if (!r) return VISE_ERR_NOT_FOUND;
    if (!clean(to, now, room) && !may_be_empty) return VISE_ERR_INVALID_ARG;
    if (strcmp(text, now)) strcpy(text, now), g_version++;
    return VISE_OK;
}
VISE_CALL vise_status_t set_info_text(Handle h, const char* text) {
    MenuRow* const r = row_of(h);
    if (!h || !text) return VISE_ERR_INVALID_ARG;
    return r && r->kind == MenuKind::Info ? set_text(r, r->about, sizeof r->about, text, true) : VISE_ERR_NOT_FOUND;
}
VISE_CALL vise_status_t set_label(Handle h, const char* text) {
    MenuRow* const r = row_of(h);
    return h && text ? set_text(r, r ? r->label : nullptr, sizeof r->label, text, false) : VISE_ERR_INVALID_ARG;
}
VISE_CALL vise_status_t set_description(Handle h, const char* text) {
    MenuRow* const r = row_of(h);
    return h ? set_text(r, r ? r->about : nullptr, sizeof r->about, text ? text : "", true) : VISE_ERR_INVALID_ARG;
}
VISE_CALL vise_status_t set_visible(Handle h, int32_t visible) {
    MenuRow* const r = row_of(h);
    if (!h || !r) return h ? VISE_ERR_NOT_FOUND : VISE_ERR_INVALID_ARG;
    if (r->hidden != !visible) r->hidden = !visible, g_version++;
    return VISE_OK;
}

VISE_CALL int32_t is_menu_open() { return g_open; }
VISE_CALL vise_status_t run_row(const char* id) { return id && *id ? VISE_ERR_UNAVAILABLE : VISE_ERR_INVALID_ARG; }
VISE_CALL vise_status_t get_row_toggle_state(const char* id, int32_t*) { return id && *id ? VISE_ERR_UNAVAILABLE : VISE_ERR_INVALID_ARG; }

struct MenuExt {
    uint32_t size;
    uint16_t major, minor;
    decltype(&register_submenu) add_page;
    decltype(&unregister_submenu) drop_page;
    decltype(&register_action) add_action;
    decltype(&register_toggle) add_toggle;
    decltype(&unregister_item) drop_row;
    decltype(&set_toggle_state) put_toggle;
    decltype(&is_menu_open) open;
    decltype(&register_int) add_int;
    decltype(&register_float) add_float;
    decltype(&register_list) add_list;
    decltype(&register_header) add_header;
    decltype(&set_int) put_int;
    decltype(&set_float) put_float;
    decltype(&set_list_index) put_list;
    decltype(&register_info) add_info;
    decltype(&set_info_text) put_info;
    decltype(&set_label) put_label;
    decltype(&set_description) put_about;
    decltype(&set_visible) show;
    decltype(&run_row) run;
    decltype(&get_row_toggle_state) state;
};
static_assert(sizeof(MenuExt) == 8 + 21 * 8 && offsetof(MenuExt, open) == 0x38 && offsetof(MenuExt, add_info) == 0x78, "como en VISE, 1.3");
constexpr MenuExt kExt = {sizeof(MenuExt), 1, 3, &register_submenu, &unregister_submenu, &register_action, &register_toggle, &unregister_item, &set_toggle_state,
                          &is_menu_open, &register_int, &register_float, &register_list, &register_header, &set_int, &set_float, &set_list_index, &register_info,
                          &set_info_text, &set_label, &set_description, &set_visible, &run_row, &get_row_toggle_state};
VISE_CALL const MenuExt* get_ext() { return &kExt; }

#define ROW_MS(name, f) {name, reinterpret_cast<void*>(&f)}
const Row kTableRows[] = {
    ROW_MS("vise_menu_get_ext_v1", get_ext), ROW_MS("vise_menu_register_submenu", register_submenu), ROW_MS("vise_menu_unregister_submenu", unregister_submenu),
    ROW_MS("vise_menu_register_action", register_action), ROW_MS("vise_menu_register_toggle", register_toggle), ROW_MS("vise_menu_unregister_item", unregister_item),
    ROW_MS("vise_menu_set_toggle_state", set_toggle_state),
};
const Table kTable = table_of(kTableRows);

void tell(const MenuRow& r) {
    if (r.kind == MenuKind::Action) reinterpret_cast<ActionFn>(r.fn)(r.user);
    else if (r.kind == MenuKind::Float) reinterpret_cast<FloatFn>(r.fn)(r.user, static_cast<float>(r.value));
    else reinterpret_cast<IntFn>(r.fn)(r.user, static_cast<int32_t>(r.value));
}
MenuRow* next_due() {
    for (int i = 0; i < g_row_count; i++)
        if (g_rows[i]->due) return g_rows[i];
    return nullptr;
}

int page_index(Handle h) {
    for (int i = 0; i < g_page_count; i++)
        if (g_pages[i]->handle == h) return i;
    return -1;
}
int visible_rows(Handle page) {
    const int at = page_index(page);
    if (at < 0) return g_page_count;
    int n = 0;
    for (int i = 0; i < g_row_count; i++)
        if (!g_rows[i]->hidden && !strcmp(g_rows[i]->page, g_pages[at]->id)) n++;
    return n;
}
MenuRow* visible_row(Handle page, int ordinal) {
    const int at = page_index(page);
    if (at < 0) return nullptr;
    for (int i = 0; i < g_row_count; i++) {
        MenuRow* const r = g_rows[i];
        if (r->hidden || strcmp(r->page, g_pages[at]->id)) continue;
        if (ordinal-- == 0) return r;
    }
    return nullptr;
}
void keep_visible() {
    const int rows = visible_rows(g_view_page);
    if (rows <= 0) g_cursor = g_top = 0;
    else {
        if (g_cursor >= rows) g_cursor = rows - 1;
        if (g_cursor < 0) g_cursor = 0;
        if (g_cursor < g_top) g_top = g_cursor;
        if (g_cursor >= g_top + kVisibleRows) g_top = g_cursor - kVisibleRows + 1;
    }
}
void move_cursor(int delta) {
    const int rows = visible_rows(g_view_page);
    if (rows <= 0) return;
    g_cursor = (g_cursor + delta + rows) % rows;
    keep_visible();
}
void use_row(MenuRow& r, int direction) {
    if (r.kind == MenuKind::Header || r.kind == MenuKind::Info) return;
    if (r.kind == MenuKind::Action) {
        if (direction == 0) menu_put(r.handle, r.value);
        return;
    }
    double value = r.value;
    if (r.kind == MenuKind::Toggle) value = value ? 0.0 : 1.0;
    else {
        value += (direction == 0 ? 1.0 : static_cast<double>(direction)) * r.step;
        if (value > r.most) value = r.least;
        if (value < r.least) value = r.most;
        if (r.kind != MenuKind::Float) value = round(value);
    }
    menu_put(r.handle, value);
}
void row_text(const MenuRow& r, char* out, size_t cap) {
    if (r.kind == MenuKind::Toggle) snprintf(out, cap, "%s  [%s]", r.label, r.value ? "ON" : "OFF");
    else if (r.kind == MenuKind::Int) snprintf(out, cap, "%s  [%d]", r.label, static_cast<int>(r.value));
    else if (r.kind == MenuKind::Float) snprintf(out, cap, "%s  [%.*f]", r.label, menu_decimals(r), r.value);
    else if (r.kind == MenuKind::List) snprintf(out, cap, "%s  [%s]", r.label, menu_option(r, static_cast<int>(r.value)));
    else if (r.kind == MenuKind::Info && r.about[0]) snprintf(out, cap, "%s: %s", r.label, r.about);
    else snprintf(out, cap, "%s", r.label);
}
ui::Rgba menu_colour(uint32_t value) {
    return {static_cast<uint8_t>(value >> 24), static_cast<uint8_t>(value >> 16),
            static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
}
void draw_menu() {
    if (!g_open) return;
    keep_visible();
    const int rows = visible_rows(g_view_page);
    const int shown = rows - g_top < kVisibleRows ? rows - g_top : kVisibleRows;
    const float body_h = kRowH * static_cast<float>(shown > 0 ? shown : 1);
    ui::rect(kMenuX, kMenuY, kMenuW, kTitleH, menu_colour(kTitleBg), 0);
    ui::rect(kMenuX, kMenuY + kTitleH, kMenuW, body_h, menu_colour(kBg), 0);
    ui::outline(kMenuX, kMenuY, kMenuW, kTitleH + body_h, 2.f, menu_colour(kBorder), 3);
    char counter[24];
    snprintf(counter, sizeof counter, "%d/%d", rows ? g_cursor + 1 : 0, rows);
    const int at = page_index(g_view_page);
    const char* title = at < 0 ? "VISE" : g_pages[at]->title;
    // Keep the page position inside a compact badge in the title bar.
    // The text API supports centred positioning, avoiding the old right-edge overflow.
    const float badge_w = 0.038f;
    const float badge_h = 0.027f;
    const float badge_x = kMenuX + kMenuW - badge_w - 0.008f;
    const float badge_y = kMenuY + (kTitleH - badge_h) * 0.5f;
    ui::text(title, kMenuX + 0.012f, kMenuY + 0.006f, kTextScale, menu_colour(kText), 2);
    ui::rect(badge_x, badge_y, badge_w, badge_h, menu_colour(kCounterBg), 2);
    ui::text(counter, badge_x + badge_w * 0.5f, badge_y + 0.004f, 0.30f, menu_colour(kText), 3, 0, true);
    for (int i = 0; i < shown; i++) {
        const int ordinal = g_top + i;
        const float y = kMenuY + kTitleH + kRowH * static_cast<float>(i);
        const bool selected = ordinal == g_cursor;
        if (selected) ui::rect(kMenuX, y, kMenuW, kRowH, menu_colour(kSelected), 1);
        char label[256];
        if (at < 0) {
            snprintf(label, sizeof label, "%s", g_pages[ordinal]->title);
        } else if (MenuRow* const r = visible_row(g_view_page, ordinal)) {
            row_text(*r, label, sizeof label);
        } else {
            label[0] = '\0';
        }
        ui::text(label, kMenuX + 0.01f, y + 0.0015f, kTextScale,
                 menu_colour(selected ? kSelectedText : kText), 2);
    }
}
void menu_input() {
    const uint32_t now = host_pad();
    const uint32_t pressed = now & ~g_last_pad;
    g_last_pad = now;
    if (pressed & kPadR3) {
        menu_shown(!g_open);
        if (g_open) g_view_page = 0, g_cursor = g_top = 0;
    }
    if (!g_open) return;
    host_hide_pad(kPadArrows | kPadCross | kPadCircle | kPadR3 | kPadLeft | kPadRight);
    if (pressed & kPadCircle) {
        if (g_view_page) g_view_page = 0, g_cursor = g_top = 0;
        else menu_shown(false);
        return;
    }
    if (pressed & kPadUp) move_cursor(-1);
    if (pressed & kPadDown) move_cursor(1);
    if (g_view_page == 0) {
        if ((pressed & kPadCross) && g_page_count) {
            if (g_cursor >= g_page_count) g_cursor = g_page_count - 1;
            if (g_cursor >= 0) g_view_page = g_pages[g_cursor]->handle, g_cursor = g_top = 0;
        }
    } else if (MenuRow* const r = visible_row(g_view_page, g_cursor)) {
        if (pressed & kPadCross) use_row(*r, 0);
        else if (pressed & kPadLeft) use_row(*r, -1);
        else if (pressed & kPadRight) use_row(*r, 1);
    }
}
}

uint32_t menu_version() { return g_version; }
int menu_page_count() { return g_page_count; }
const MenuPage& menu_page(int i) { return *g_pages[i]; }
int menu_row_count() { return g_row_count; }
const MenuRow& menu_row(int i) { return *g_rows[i]; }
const char* menu_option(const MenuRow& r, int i) { return r.options && i >= 0 && i <= r.most ? r.options + static_cast<size_t>(i) * kMenuLabel : ""; }
int menu_decimals(const MenuRow& r) {
    constexpr int kMost = 6;
    int n = 0;
    for (double step = r.step; r.kind == MenuKind::Float && n < kMost; step *= 10, n++) {
        const double whole = round(step);
        if (whole >= 1 && fabs(step - whole) <= 0.001 * whole) break;
    }
    return n;
}
const char* menu_module(const void* owner) {
    const Module* const m = owner ? module_at(owner) : nullptr;
    return m ? m->name : "";
}

bool menu_put(Handle h, double value) {
    MenuRow* const r = row_of(h);
    if (!r || !r->fn || !isfinite(value)) return false;
    if (r->kind == MenuKind::Action) return r->due++, true;
    r->value = within(*r, r->kind == MenuKind::Float ? value : round(value));
    return r->due = 1, g_version++, true;
}
void menu_shown(bool open) {
    g_open = open;
    if (!open) g_view_page = 0, g_cursor = g_top = 0;
    g_last_pad = host_pad();
}
bool menu_is_shown() { return g_open; }

// Remove menu registrations owned by a plugin whose initialization failed.
// The PS5 port currently has no hot-unload path, so this is also the safe
// lifecycle cleanup point available for partially initialized plugins.
void vise_menu_forget(const void* owner) {
    if (!owner) return;
    drop_rows([&](const MenuRow& r) {
        const Module* const callback_module = r.fn ? module_at(r.fn) : nullptr;
        return r.owner == owner || (callback_module && callback_module->base == owner);
    });
    for (int i = g_page_count; i-- > 0;)
        if (g_pages[i]->owner == owner) drop_page(i);
}

void vise_menu_diagnostics(int runtime, int watcher, int loaded, int failed, int scripts, const char* watch_result, const char* watch_path, const char* fs_result) {
    static constexpr char kId[] = "7osml_diagnostics";
    static constexpr char kTitle[] = "7OS Loader | Diagnostics";
    if (!page_named(kId)) {
        if (g_page_count >= kMenuPages) return;
        MenuPage made{};
        strcpy(made.id, kId);
        strcpy(made.title, kTitle);
        made.handle = ++g_last;
        MenuPage* const fresh = static_cast<MenuPage*>(malloc(sizeof made));
        if (!fresh) return;
        *fresh = made;
        g_pages[g_page_count++] = fresh;
        g_version++;
    }

    const char* const labels[] = {"Luau runtime", "Script watcher", "VISE plugins", "Script folder", "Watcher result", "Watched path", "Filesystem check", "Luau scripts detected"};
    char values[8][96];
    snprintf(values[0], sizeof values[0], "%s", runtime ? "Available" : "Missing: compatible runtime not loaded");
    snprintf(values[1], sizeof values[1], "%s", watcher > 0 ? "Active" : watcher == 0 ? "Failed to start" : "Unavailable");
    snprintf(values[2], sizeof values[2], "%d loaded, %d failed", loaded, failed);
    snprintf(values[3], sizeof values[3], "%s", watcher > 0 ? "scripts/ is being watched" : "scripts/ is not being watched");
    snprintf(values[4], sizeof values[4], "%s", watch_result && watch_result[0] ? watch_result : "Unknown");
    snprintf(values[5], sizeof values[5], "%s", watch_path && watch_path[0] ? watch_path : "Unknown");
    snprintf(values[6], sizeof values[6], "%s", fs_result && fs_result[0] ? fs_result : "Unknown");
    snprintf(values[7], sizeof values[7], "%d found in VFS", scripts);

    for (int i = 0; i < 8; i++) {
        MenuRow* row = nullptr;
        for (int n = 0; n < g_row_count; n++) {
            if (!strcmp(g_rows[n]->page, kId) && !strcmp(g_rows[n]->label, labels[i])) {
                row = g_rows[n];
                break;
            }
        }
        if (!row) {
            if (g_row_count >= kMenuRows) return;
            row = static_cast<MenuRow*>(malloc(sizeof *row));
            if (!row) return;
            *row = {};
            row->handle = ++g_last;
            row->kind = MenuKind::Info;
            strcpy(row->page, kId);
            strcpy(row->label, labels[i]);
            g_rows[g_row_count++] = row;
        }
        snprintf(row->about, sizeof row->about, "%s", values[i]);
        row->hidden = false;
    }
    g_version++;
}


void vise_menu_execution(uint64_t tick_calls) {
    static constexpr char kId[] = "7osml_diagnostics";
    static constexpr char kLabel[] = "VISE tick callbacks";
    char value[96];
    snprintf(value, sizeof value, "%llu", static_cast<unsigned long long>(tick_calls));
    MenuRow* row = nullptr;
    for (int n = 0; n < g_row_count; n++) {
        if (!strcmp(g_rows[n]->page, kId) && !strcmp(g_rows[n]->label, kLabel)) {
            row = g_rows[n];
            break;
        }
    }
    if (!row) {
        if (g_row_count >= kMenuRows) return;
        row = static_cast<MenuRow*>(malloc(sizeof *row));
        if (!row) return;
        *row = {};
        row->handle = ++g_last;
        row->kind = MenuKind::Info;
        strcpy(row->page, kId);
        strcpy(row->label, kLabel);
        g_rows[g_row_count++] = row;
    }
    snprintf(row->about, sizeof row->about, "%s", value);
    row->hidden = false;
    g_version++;
}

void vise_menu_luau_scripts(int active, int errors, const char* status) {
    static constexpr char kId[] = "7osml_diagnostics";
    static constexpr const char* labels[] = {
        "Luau scripts active", "Luau scripts with errors", "Luau script status"
    };
    char values[3][96];
    if (active < 0 || errors < 0) {
        snprintf(values[0], sizeof values[0], "unavailable");
        snprintf(values[1], sizeof values[1], "unavailable");
    } else {
        snprintf(values[0], sizeof values[0], "%d", active);
        snprintf(values[1], sizeof values[1], "%d", errors);
    }
    snprintf(values[2], sizeof values[2], "%s", status ? status : "unknown");
    for (int i = 0; i < 3; i++) {
        MenuRow* row = nullptr;
        for (int n = 0; n < g_row_count; n++) {
            if (!strcmp(g_rows[n]->page, kId) && !strcmp(g_rows[n]->label, labels[i])) {
                row = g_rows[n];
                break;
            }
        }
        if (!row) {
            if (g_row_count >= kMenuRows) return;
            row = static_cast<MenuRow*>(malloc(sizeof *row));
            if (!row) return;
            *row = {};
            row->handle = ++g_last;
            row->kind = MenuKind::Info;
            strcpy(row->page, kId);
            strcpy(row->label, labels[i]);
            g_rows[g_row_count++] = row;
        }
        snprintf(row->about, sizeof row->about, "%s", values[i]);
        row->hidden = false;
    }
    g_version++;
}

void vise_menu_plugins(const char* const* names, const char* const* details, int count) {
    static constexpr char kId[] = "7osml_vise_plugins";
    static constexpr char kTitle[] = "VISE Plugins";
    if (count < 0) count = 0;
    if (count > 8) count = 8;
    if (!page_named(kId)) {
        if (g_page_count >= kMenuPages) return;
        MenuPage made{};
        strcpy(made.id, kId);
        strcpy(made.title, kTitle);
        made.handle = ++g_last;
        MenuPage* const fresh = static_cast<MenuPage*>(malloc(sizeof made));
        if (!fresh) return;
        *fresh = made;
        g_pages[g_page_count++] = fresh;
        g_version++;
    }
    for (int i = 0; i < 8; i++) {
        char label[kMenuLabel];
        char about[kMenuAbout];
        snprintf(label, sizeof label, "Plugin %d", i + 1);
        if (i < count && names && names[i] && names[i][0]) {
            snprintf(label, sizeof label, "%s", names[i]);
            snprintf(about, sizeof about, "%s", details && details[i] ? details[i] : "Discovered");
        } else {
            snprintf(about, sizeof about, "%s", "No plugin discovered");
        }
        MenuRow* row = nullptr;
        for (int n = 0; n < g_row_count; n++) {
            if (!strcmp(g_rows[n]->page, kId) && !strcmp(g_rows[n]->label, label)) {
                row = g_rows[n];
                break;
            }
        }
        if (!row) {
            if (g_row_count >= kMenuRows) return;
            row = static_cast<MenuRow*>(malloc(sizeof *row));
            if (!row) return;
            *row = {};
            row->handle = ++g_last;
            row->kind = MenuKind::Info;
            strcpy(row->page, kId);
            strcpy(row->label, label);
            g_rows[g_row_count++] = row;
        }
        snprintf(row->about, sizeof row->about, "%s", about);
        row->hidden = i >= count;
    }
    g_version++;
}

namespace {
struct PackageControl { char id[kMenuId]; MenuRow* row; };
PackageControl g_package_controls[128];
int g_package_control_count;
bool package_id_valid(const char* id) {
    size_t n = 0;
    if (!id || !*id) return false;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(id); *p; ++p, ++n) {
        const unsigned char c = *p;
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (n == 0 ? !alnum : !(alnum || c == '_' || c == '-' || c == '.')) return false;
        if (n >= 64) return false;
    }
    return true;
}
VISE_CALL void package_toggle(void* user, int32_t enabled) {
    PackageControl* const item = static_cast<PackageControl*>(user);
    if (!item) return;
    char path[896];
    if (snprintf(path, sizeof path, "/data/viceport/packages/%s/.7os-disabled", item->id) >= static_cast<int>(sizeof path)) return;
    if (enabled) {
        if (unlink(path) && errno != ENOENT) {
            if (item->row) item->row->value = 0;
            logf("[7os] cannot enable package %s: filesystem error", item->id);
            return;
        }
    } else {
        const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd < 0) {
            if (item->row) item->row->value = 1;
            logf("[7os] cannot disable package %s: filesystem error", item->id);
            return;
        }
        close(fd);
    }
    logf("[7os] package %s set %s; restart loader to apply", item->id, enabled ? "enabled" : "disabled");
}
}
void vise_menu_packages() {
    static constexpr char kId[] = "7osml_vise_mods";
    static constexpr char kTitle[] = "VISE Mods";
    if (page_named(kId) || g_page_count >= kMenuPages) return;
    MenuPage made{};
    strcpy(made.id, kId);
    strcpy(made.title, kTitle);
    made.handle = ++g_last;
    MenuPage* const page = static_cast<MenuPage*>(malloc(sizeof made));
    if (!page) return;
    *page = made;
    g_pages[g_page_count++] = page;
    MenuRow* const note = static_cast<MenuRow*>(calloc(1, sizeof(MenuRow)));
    if (note && g_row_count < kMenuRows) {
        note->handle = ++g_last;
        note->kind = MenuKind::Info;
        strcpy(note->page, kId);
        strcpy(note->label, "Changes apply after restart");
        strcpy(note->about, "Toggle a package, then restart the loader.");
        g_rows[g_row_count++] = note;
    } else free(note);
    DIR* const dir = opendir("/data/viceport/packages");
    for (struct dirent* entry; dir && g_package_control_count < 128 && g_row_count < kMenuRows && (entry = readdir(dir));) {
        if (entry->d_name[0] == '.' || !package_id_valid(entry->d_name)) continue;
        char package[768], manifest[896], disabled[896];
        struct stat st;
        if (snprintf(package, sizeof package, "/data/viceport/packages/%s", entry->d_name) >= static_cast<int>(sizeof package) ||
            snprintf(manifest, sizeof manifest, "%s/vise.mod.json", package) >= static_cast<int>(sizeof manifest) ||
            snprintf(disabled, sizeof disabled, "%s/.7os-disabled", package) >= static_cast<int>(sizeof disabled) ||
            lstat(package, &st) || !S_ISDIR(st.st_mode) || lstat(manifest, &st) || !S_ISREG(st.st_mode)) continue;
        PackageControl& control = g_package_controls[g_package_control_count];
        strcpy(control.id, entry->d_name);
        MenuRow* const row = static_cast<MenuRow*>(calloc(1, sizeof(MenuRow)));
        if (!row) continue;
        row->handle = ++g_last;
        row->kind = MenuKind::Toggle;
        row->fn = reinterpret_cast<void*>(&package_toggle);
        row->user = &control;
        row->value = lstat(disabled, &st) != 0;
        row->least = 0;
        row->most = 1;
        row->step = 1;
        strcpy(row->page, kId);
        if (!clean(control.id, row->label, sizeof row->label)) { free(row); continue; }
        strcpy(row->about, "Restart loader to apply changes.");
        control.row = row;
        g_rows[g_row_count++] = row;
        ++g_package_control_count;
    }
    if (dir) closedir(dir);
    if (!g_package_control_count) {
        MenuRow* const empty = static_cast<MenuRow*>(calloc(1, sizeof(MenuRow)));
        if (empty && g_row_count < kMenuRows) {
            empty->handle = ++g_last;
            empty->kind = MenuKind::Info;
            strcpy(empty->page, kId);
            strcpy(empty->label, "No packages found");
            g_rows[g_row_count++] = empty;
        } else free(empty);
    }
    g_version++;
}
const Table* vise_menu_table() { return &kTable; }
void vise_menu_frame() {
    while (MenuRow* const r = next_due()) {
        r->due--;
        const MenuRow now = *r;
        tell(now);
    }
    menu_input();
    draw_menu();
}
}
}
