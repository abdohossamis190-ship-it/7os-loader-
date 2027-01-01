#include "vise_settings_page.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "host_api.h"
#include "vise_menu.h"
#include "vise_settings_page.h"

namespace vp {
namespace pe {
namespace {

constexpr uint32_t kPadUp = 0x1000, kPadRight = 0x2000, kPadDown = 0x4000, kPadLeft = 0x8000;
constexpr uint32_t kPadCircle = 0x20, kPadCross = 0x40, kPadL1 = 0x4, kPadR1 = 0x8;
constexpr uint32_t kPadUse = kPadUp | kPadRight | kPadDown | kPadLeft | kPadCircle | kPadCross | kPadL1 | kPadR1;
constexpr int kVisible = 8;
constexpr uint32_t kBg = 0x0A101DFF, kPanel = 0x111B2BEE, kLine = 0x2A3C55FF;
constexpr uint32_t kText = 0xF2F6FFFF, kQuiet = 0x9BAEC8FF, kAccent = 0x64DDF7FF, kSelected = 0x1D3850FF;

struct PageRef { const char* id; const char* title; const char* about; const void* owner; bool general; };
PageRef g_pages[kMenuPages + 1];
int g_pages_count, g_page_cursor, g_page_top;
int g_row_cursor, g_row_top;
bool g_inside_rows;
uint32_t g_before;

bool visible_row(const MenuRow& r) { return !r.hidden; }
void build_pages() {
    g_pages_count = 0;
    bool general = false;
    for (int i = 0; i < menu_row_count(); i++)
        if (visible_row(menu_row(i)) && !menu_row(i).page[0]) { general = true; break; }
    if (general) g_pages[g_pages_count++] = {"", "General settings", "Settings registered without a submenu.", nullptr, true};
    for (int i = 0; i < menu_page_count() && g_pages_count < kMenuPages + 1; i++) {
        const MenuPage& p = menu_page(i);
        g_pages[g_pages_count++] = {p.id, p.title, p.about, p.owner, false};
    }
}
int rows_for(const PageRef& page, int* indices) {
    int count = 0;
    for (int i = 0; i < menu_row_count(); i++) {
        const MenuRow& r = menu_row(i);
        if (visible_row(r) && !strcmp(r.page, page.id)) indices[count++] = i;
    }
    return count;
}
int clamp_top(int cursor, int count, int top) {
    if (cursor < top) top = cursor;
    if (cursor >= top + kVisible) top = cursor - kVisible + 1;
    if (top < 0) top = 0;
    if (top > count - kVisible) top = count > kVisible ? count - kVisible : 0;
    return top;
}
void fit_text(const char* from, char* to, size_t room, float width, float size) {
    if (!from) from = "";
    size_t n = strlen(from);
    if (n >= room) n = room - 1;
    memcpy(to, from, n);
    to[n] = 0;
    while (n && host_text_width(to, size) > width) {
        do { --n; } while (n && (static_cast<unsigned char>(from[n]) & 0xC0) == 0x80);
        to[n] = 0;
    }
}
void draw_frame(const char* eyebrow, const char* title, const char* about, int index, int count) {
    host_rect(0.f, 0.f, 1.f, 1.f, kBg);
    host_rect(0.065f, 0.07f, 0.87f, 0.86f, kPanel);
    host_rect(0.065f, 0.07f, 0.87f, 0.004f, kAccent);
    host_text("7OS  /  VISE", 0.09f, 0.095f, 0.026f, kAccent, 0);
    host_text(eyebrow, 0.09f, 0.15f, 0.022f, kQuiet, 0);
    char safe[160], counter[32];
    fit_text(title, safe, sizeof safe, 0.80f, 0.048f);
    host_text(safe, 0.09f, 0.19f, 0.048f, kText, 0);
    fit_text(about, safe, sizeof safe, 0.80f, 0.021f);
    host_text(safe, 0.09f, 0.255f, 0.021f, kQuiet, 0);
    snprintf(counter, sizeof counter, "%d / %d", count ? index + 1 : 0, count);
    host_text(counter, 0.88f, 0.255f, 0.021f, kAccent, 2);
}
void draw_pages() {
    const PageRef& p = g_pages[g_page_cursor];
    draw_frame("OPTIONS  /  SETTINGS", p.title, p.about, g_page_cursor, g_pages_count);
    for (int i = 0; i < g_pages_count && i < kVisible; i++) {
        const int at = g_page_top + i;
        if (at >= g_pages_count) break;
        const float y = 0.32f + i * 0.067f;
        if (at == g_page_cursor) host_rect(0.09f, y, 0.82f, 0.055f, kSelected);
        host_text(g_pages[at].title, 0.11f, y + 0.012f, 0.027f, at == g_page_cursor ? kAccent : kText, 0);
        if (!g_pages[at].general) {
            char module[96];
            fit_text(menu_module(g_pages[at].owner), module, sizeof module, 0.34f, 0.018f);
            host_text(module, 0.89f, y + 0.016f, 0.018f, kQuiet, 2);
        }
    }
    host_text("X  Open", 0.09f, 0.86f, 0.022f, kAccent, 0);
    host_text("O  Close", 0.82f, 0.86f, 0.022f, kQuiet, 2);
}
void value_text(const MenuRow& r, char* out, size_t room) {
    if (r.kind == MenuKind::Toggle) snprintf(out, room, "%s", r.value != 0 ? "ON" : "OFF");
    else if (r.kind == MenuKind::Int) snprintf(out, room, "%.0f", r.value);
    else if (r.kind == MenuKind::Float) snprintf(out, room, "%.*f", menu_decimals(r), r.value);
    else if (r.kind == MenuKind::List) snprintf(out, room, "%s", menu_option(r, static_cast<int>(r.value)));
    else if (r.kind == MenuKind::Info) snprintf(out, room, "%s", r.about);
    else snprintf(out, room, "%s", r.kind == MenuKind::Action ? "RUN" : "");
}
bool can_change(const MenuRow& r) { return r.kind != MenuKind::Header && r.kind != MenuKind::Info; }
double next_value(const MenuRow& r, int direction) {
    if (r.kind == MenuKind::Toggle) return r.value == 0;
    if (r.kind == MenuKind::List) {
        int next = static_cast<int>(r.value) + direction;
        if (next < r.least) next = static_cast<int>(r.most);
        if (next > r.most) next = static_cast<int>(r.least);
        return next;
    }
    const double next = r.kind == MenuKind::Float
        ? r.least + (round((r.value - r.least) / r.step) + direction) * r.step
        : r.value + direction * r.step;
    return next < r.least ? r.least : next > r.most ? r.most : next;
}
void draw_rows(const PageRef& page, const int* indices, int count) {
    const MenuRow& selected = menu_row(indices[g_row_cursor]);
    draw_frame(page.title, page.title, selected.about, g_row_cursor, count);
    for (int i = 0; i < kVisible; i++) {
        const int at = g_row_top + i;
        if (at >= count) break;
        const MenuRow& r = menu_row(indices[at]);
        const float y = 0.32f + i * 0.067f;
        if (at == g_row_cursor) host_rect(0.09f, y, 0.82f, 0.055f, kSelected);
        if (r.kind == MenuKind::Header) {
            host_text(r.label, 0.11f, y + 0.012f, 0.025f, kAccent, 0);
            continue;
        }
        char value[256], label[128];
        value_text(r, value, sizeof value);
        fit_text(r.label, label, sizeof label, 0.55f, 0.024f);
        host_text(label, 0.11f, y + 0.012f, 0.024f, at == g_row_cursor ? kAccent : kText, 0);
        fit_text(value, value, sizeof value, 0.20f, 0.022f);
        host_text(value, 0.89f, y + 0.014f, 0.022f, can_change(r) ? kAccent : kQuiet, 2);
    }
    host_text("Up / Down  Navigate", 0.09f, 0.86f, 0.019f, kQuiet, 0);
    host_text("Left / Right  Change", 0.43f, 0.86f, 0.019f, kQuiet, 0);
    host_text("O  Back", 0.89f, 0.86f, 0.019f, kAccent, 2);
}
void page_run() {
    // A runs_paused script may also be resumed by the normal tick scheduler.
    // Do not exit just because the first resume happened before the paused tick.
    while (!host_in_pause()) host_wait(0);
    g_before = 0;
    g_page_cursor = g_page_top = g_row_cursor = g_row_top = 0;
    g_inside_rows = false;
    menu_shown(true);
    while (host_in_pause()) {
        const uint32_t now = host_pad();
        const uint32_t hit = now & ~g_before;
        g_before = now;
        host_hide_pad(kPadUse);
        build_pages();
        if (g_page_cursor >= g_pages_count) g_page_cursor = g_pages_count ? g_pages_count - 1 : 0;
        g_page_top = clamp_top(g_page_cursor, g_pages_count, g_page_top);
        if (!g_pages_count) {
            draw_frame("OPTIONS  /  SETTINGS", "No VISE settings", "Installed plugins have not registered any settings yet.", 0, 0);
            host_text("O  Close", 0.89f, 0.86f, 0.022f, kAccent, 2);
            if (hit & kPadCircle) break;
            host_wait(0);
            continue;
        }
        if (!g_inside_rows) {
            if (hit & kPadUp) g_page_cursor = (g_page_cursor + g_pages_count - 1) % g_pages_count;
            if (hit & kPadDown) g_page_cursor = (g_page_cursor + 1) % g_pages_count;
            g_page_top = clamp_top(g_page_cursor, g_pages_count, g_page_top);
            if (hit & kPadCross) g_inside_rows = true, g_row_cursor = g_row_top = 0;
            if (hit & kPadCircle) break;
            draw_pages();
        } else {
            int indices[kMenuRows];
            const PageRef page = g_pages[g_page_cursor];
            const int count = rows_for(page, indices);
            if (!count) { g_inside_rows = false; host_wait(0); continue; }
            if (g_row_cursor >= count) g_row_cursor = count - 1;
            if (hit & kPadUp) g_row_cursor = (g_row_cursor + count - 1) % count;
            if (hit & kPadDown) g_row_cursor = (g_row_cursor + 1) % count;
            g_row_top = clamp_top(g_row_cursor, count, g_row_top);
            const MenuRow& r = menu_row(indices[g_row_cursor]);
            if (can_change(r)) {
                if (hit & kPadLeft) menu_put(r.handle, next_value(r, -1));
                if (hit & kPadRight) menu_put(r.handle, next_value(r, 1));
                if ((hit & kPadCross) && (r.kind == MenuKind::Action || r.kind == MenuKind::Toggle))
                    menu_put(r.handle, next_value(r, 1));
            }
            if (hit & kPadCircle) g_inside_rows = false;
            draw_rows(page, indices, count);
        }
        host_wait(0);
    }
    menu_shown(false);
    vise_menu_page_closed();
}
}

void vise_settings_page_run() { page_run(); }

}
}
