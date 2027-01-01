#include "app_icons.h"

#include "bc7.h"

#include <stdio.h>
#include <string.h>
#include <xmmintrin.h>

#include "surface.h"
#include "texobj.h"
#include "ui.h"
#include "ui_pictures.h"
#include "watch.h"

#ifndef VP_APP_ICONS
#define VP_APP_ICONS 0
#endif
uint32_t vp_app_icons = VP_APP_ICONS;

namespace vp {
namespace ui {
namespace {

constexpr uint32_t kSheetSide = 512, kSheetBytes = kSheetSide * kSheetSide, kBlock = 16, kIconBlocks = kAppIconSide / 4;
constexpr uint64_t kNameTag = 0x7670'6963'6f6e'0000ull;
constexpr int kNotes = 64;
static_assert(kAppIconMost == kIconCells && kAppIconSide == kIconSide && kAppIconMost <= kPictures, "una casilla por icono");

using StoreFn = uint64_t (*)(uint64_t ctx, uint64_t name, uint64_t provider, uint32_t option, __m128 size, __m128 crop);
using TxdFn = uint64_t (*)(uint64_t ctx, uint64_t dict, uint32_t texture, uint64_t provider, uint32_t option, __m128 size, __m128 crop);

struct Note { uint64_t name, result; uint32_t option; float size[2], crop[4]; uint32_t done; };
PictureGame g_game;
SpriteTex g_tex;
void (*g_log)(const char*);
void* (*g_take)(size_t);
void (*g_give)(void*);
uint8_t *g_sheet, *g_kept, *g_pixels;
int g_count;
bool g_changed, g_shown;
bool g_usable;
uint32_t g_frame;
uint8_t g_pending[kAppIconMost][kAppIconBytes];
bool g_committed[kAppIconMost];
Note g_notes[kNotes];
uint32_t g_noted, g_told;
AppIconStats g_stats;
WatchState g_store_watch = kWatchFree;
bool g_store_watch_reported, g_sheet_reported;

bool ours(uint64_t name) { return name - kNameTag < static_cast<uint64_t>(kAppIconMost); }

void note(uint64_t name, uint64_t result, uint32_t option, __m128 size, __m128 crop) {
    const uint32_t have = __atomic_load_n(&g_noted, __ATOMIC_ACQUIRE);
    for (uint32_t i = 0; i < have && i < kNotes; i++)
        if (__atomic_load_n(&g_notes[i].name, __ATOMIC_RELAXED) == name) return;
    const uint32_t at = have < kNotes ? __atomic_fetch_add(&g_noted, 1, __ATOMIC_ACQ_REL) : kNotes;
    if (at >= kNotes) return;
    Note& n = g_notes[at];
    float s[4];
    _mm_storeu_ps(s, size), _mm_storeu_ps(n.crop, crop);
    n.size[0] = s[0], n.size[1] = s[1], n.option = option, n.result = result;
    __atomic_store_n(&n.name, name, __ATOMIC_RELAXED);
    __atomic_store_n(&n.done, 1u, __ATOMIC_RELEASE);
}

uint64_t on_store(uint64_t ctx, uint64_t name, uint64_t provider, uint32_t option, __m128 size, __m128 crop) {
    const StoreFn original = reinterpret_cast<StoreFn>(watch_original(g_game.store));
    if (!ours(name)) {
        const uint64_t image = original(ctx, name, provider, option, size, crop);
        note(name, image, option, size, crop);
        return image;
    }
    __atomic_fetch_add(&g_stats.asked, 1, __ATOMIC_RELAXED);
    uint64_t image = 0;
    Picture p;
    if (__atomic_load_n(&vp_app_icons, __ATOMIC_ACQUIRE) == 1 && __atomic_load_n(&g_usable, __ATOMIC_ACQUIRE) && picture_find(name, &p)) {
        const __m128 part = _mm_setr_ps(p.crop.x, p.crop.y, p.crop.w, p.crop.h);
        image = reinterpret_cast<TxdFn>(g_game.txd)(ctx, p.tex.dict, p.tex.tex, provider, option, size, part);
    }
    __atomic_fetch_add(image ? &g_stats.given : &g_stats.grey, 1, __ATOMIC_RELAXED);
    if (!image) image = original(ctx, kGreyIcon, provider, option, size, crop);
    note(name, image, option, size, crop);
    return image;
}

void tell() {
    const uint32_t have = __atomic_load_n(&g_noted, __ATOMIC_ACQUIRE);
    for (; g_log && g_told < have && g_told < kNotes && __atomic_load_n(&g_notes[g_told].done, __ATOMIC_ACQUIRE); g_told++) {
        const Note& n = g_notes[g_told];
        char line[200];
        snprintf(line, sizeof line, "iconos: pide %u:%u%s, opcion %u, tamano %dx%d, recorte %d,%d %dx%d%s", static_cast<uint32_t>(n.name >> 32),
                 static_cast<uint32_t>(n.name), ours(n.name) ? " (nuestro)" : n.name == kGreyIcon ? " (el gris)" : "", n.option, static_cast<int>(n.size[0]),
                 static_cast<int>(n.size[1]), static_cast<int>(n.crop[0]), static_cast<int>(n.crop[1]), static_cast<int>(n.crop[2]),
                 static_cast<int>(n.crop[3]), n.result ? "" : ": sin imagen");
        g_log(line);
    }
}

uint8_t* find_pixels() {
    const TexLookup lookup = ui_texture_lookup();
    const uint64_t obj = lookup && sprite_tex_set(g_tex) ? lookup(g_tex.dict, g_tex.tex) : 0;
    return obj ? reinterpret_cast<uint8_t*>(bc7_pixels(obj, kSheetSide)) : nullptr;
}

void give_back() {
    if (g_pixels && find_pixels() == g_pixels && !memcmp(g_pixels, g_sheet, kBlock)) memcpy(g_pixels, g_kept, kSheetBytes), tex_publish(g_pixels, kSheetBytes);
    g_pixels = nullptr;
    g_shown = false;
    surface_without(g_tex, false);
}

void write() {
    if (!g_usable) return g_shown ? give_back() : void();
    surface_without(g_tex, true);
    uint8_t* const now = find_pixels();
    // Texture lookup can become invalid between the frame-level availability
    // check and this write (for example while the game rebuilds its atlas).
    // Never dereference a missing texture; release our surface suppression
    // and retry on a later frame instead.
    if (!now) {
        __atomic_store_n(&g_usable, false, __ATOMIC_RELEASE);
        if (g_shown) give_back();
        else surface_without(g_tex, false);
        if (!g_sheet_reported) {
            if (g_log) g_log("iconos: atlas desaparecio durante la escritura; reintentando");
            g_sheet_reported = true;
        }
        return;
    }
    const bool kept = now == g_pixels && !memcmp(now, g_sheet, kBlock);
    if (kept && !g_changed) return;
    if (!kept) memcpy(g_kept, now, kSheetBytes);
    memcpy(now, g_sheet, kSheetBytes);
    tex_publish(now, kSheetBytes);
    g_pixels = now;
    g_changed = false;
    g_shown = true;
    g_stats.writes++;
}

}

bool ensure_sheet() {
    if (g_sheet) return true;
    if (!g_take) return false;
    uint8_t* const both = static_cast<uint8_t*>(g_take(2 * kSheetBytes));
    if (!both) return false;
    memset(both, 0, kSheetBytes);
    g_kept = both + kSheetBytes;
    __atomic_store_n(&g_sheet, both, __ATOMIC_RELEASE);
    return true;
}

bool commit_icon(int index) {
    if (index < 0 || index >= g_count) return false;
    if (g_committed[index]) return true;
    if (!g_game.store || !g_game.txd || !ensure_sheet()) return false;
    const PictureCrop at = picture_cell(index);
    for (uint32_t y = 0; y < kIconBlocks; ++y)
        memcpy(g_sheet + block16_offset(at.x / 4u, at.y / 4u + y, kSheetSide),
               g_pending[index] + y * kIconBlocks * kBlock, kIconBlocks * kBlock);
    const uint64_t name = kNameTag + static_cast<uint64_t>(index);
    if (!picture_set(name, {g_tex, at})) return false;
    g_committed[index] = true;
    g_changed = true;
    return true;
}

void commit_pending() {
    for (int i = 0; i < g_count; ++i) (void)commit_icon(i);
}

void app_icons_install(const PictureGame& game, SpriteTex sheet, void (*log)(const char*)) {
    const bool changed = g_tex.dict != sheet.dict || g_tex.tex != sheet.tex;
    if (changed && g_shown) give_back();

    g_game = game, g_tex = sheet, g_log = log;
    if (!g_count) return;

    // App registration can happen before the game's picture dictionary is
    // discovered. Commit queued icons now, and rebind committed entries when
    // the game replaces its atlas.
    int rebound = 0;
    if (changed) {
        for (int i = 0; i < g_count; ++i) {
            if (!g_committed[i]) continue;
            const uint64_t name = kNameTag + static_cast<uint64_t>(i);
            if (picture_set(name, {g_tex, picture_cell(i)})) ++rebound;
            else g_committed[i] = false;
        }
    }
    commit_pending();
    g_changed = true;
    __atomic_store_n(&g_usable, false, __ATOMIC_RELEASE);
    g_sheet_reported = false;
    if (g_log) {
        char line[112];
        snprintf(line, sizeof line, "iconos: atlas cambiado; %d de %d iconos reasignados", rebound, g_count);
        g_log(line);
    }
    (void)app_icons_ready();
}
void app_icons_memory(void* (*take)(size_t), void (*give)(void*)) { g_take = take, g_give = give; }

uint64_t app_icon_add(const uint8_t blocks[kAppIconBytes]) {
    if (!blocks || g_count == kAppIconMost) return 0;
    const int index = g_count++;
    memcpy(g_pending[index], blocks, kAppIconBytes);
    const uint64_t name = kNameTag + static_cast<uint64_t>(index);
    // Defer picture registration if the game's texture dictionary is not
    // ready yet. The stable icon name is returned immediately and the frame
    // loop retries the queued image once the game exposes its atlas.
    (void)commit_icon(index);
    __atomic_store_n(&vp_app_icons, 1u, __ATOMIC_RELEASE);
    (void)app_icons_ready();
    return name;
}

bool app_icons_any() { return g_count != 0; }
bool app_icons_ready() { return g_count && g_game.store && watch_function(g_game.store, reinterpret_cast<uint64_t>(&on_store)) == kWatchOn; }

void app_icons_frame(bool phone_out) {
    if (!g_count) return;
    commit_pending();
    tell();
    // The loader services kWatchWanted asynchronously. Calling
    // watch_function again does not re-arm kWatchFailed, so keep the actual
    // state and report a permanent hook failure instead of pretending that a
    // second identical request is a retry.
    g_store_watch = g_game.store ? watch_function(g_game.store, reinterpret_cast<uint64_t>(&on_store)) : kWatchFree;
    if (g_store_watch == kWatchFailed && !g_store_watch_reported) {
        if (g_log) g_log("iconos: fallo permanente al enganchar picture-store; iconos personalizados no disponibles");
        g_store_watch_reported = true;
    } else if (g_store_watch == kWatchOn && g_store_watch_reported) {
        if (g_log) g_log("iconos: picture-store enganchado");
        g_store_watch_reported = false;
    }
    constexpr uint32_t kLook = 32;
    if (phone_out || g_frame++ % kLook == 0) {
        const bool usable = find_pixels() != nullptr;
        __atomic_store_n(&g_usable, usable, __ATOMIC_RELEASE);
        if (!usable && !g_sheet_reported) {
            if (g_log) g_log("iconos: no se encuentra la textura del atlas");
            g_sheet_reported = true;
        } else if (usable) g_sheet_reported = false;
    }
    if (phone_out && vp_app_icons == 1) write();
    else if (g_shown) give_back();
}

AppIconStats app_icons_stats() { return g_stats; }

void app_icons_reset() {
    // Restore the game's atlas before releasing our saved original pixels.
    // give_back() only writes them when the live texture still matches the
    // buffer we replaced, so a game-owned replacement is left untouched.
    if (g_shown) give_back();
    if (g_sheet && g_give) g_give(g_sheet);
    g_sheet = g_kept = g_pixels = nullptr;
    g_game = PictureGame{};
    g_count = 0;
    g_changed = g_shown = g_usable = false;
    g_frame = 0;
    memset(g_pending, 0, sizeof g_pending);
    memset(g_committed, 0, sizeof g_committed);
    memset(g_notes, 0, sizeof g_notes);
    g_noted = g_told = 0;
    g_stats = AppIconStats{};
    g_store_watch = kWatchFree;
    g_store_watch_reported = g_sheet_reported = false;
    vp_app_icons = 0;
    pictures_clear();
}

}
}
