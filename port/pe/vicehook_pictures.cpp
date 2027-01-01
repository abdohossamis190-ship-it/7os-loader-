// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#include <strings.h>

#include <algorithm>
#include <memory>

#include "../../host/core/gamepics.h"
#include "../../host/ui/bc7.h"
#include "../../host/ui/name64.h"
#include "../../host/ui/swaps.h"
#include "../../host/ui/texobj.h"
#include "../dll/game_names.h"
#include "../web/picture.h"
#include "gamestore.h"
#include "gone.h"
#include "guard.h"
#include "store.h"
#include "thread.h"
#include "vfs.h"
#include "vicehook.h"

namespace vp {
namespace pe {
namespace {

using Key = unsigned long long;
constexpr size_t kMostFile = 32u << 20;
constexpr uint32_t kMostPiece = 16u << 20;

bool g_busy;
struct Lock {
    Lock() { while (__atomic_exchange_n(&g_busy, true, __ATOMIC_ACQUIRE)) __builtin_ia32_pause(); }
    ~Lock() { __atomic_store_n(&g_busy, false, __ATOMIC_RELEASE); }
};
bool g_working, g_changed;
void work();
void start() {
    g_changed = true;
    if (!g_working) g_working = host_start_script(&work, true);
}

uint32_t times_opacity(uint32_t p) {
    const uint32_t a = p >> 24;
    const auto part = [&](int s) { return ((p >> s & 255) * a + 127) / 255 << s; };
    return a << 24 | part(16) | part(8) | part(0);
}

constexpr int kThumbs = 128, kThumbSide = 256, kStillMaking = -2, kNone = -1;
struct Thumb { uint64_t key; int side, id; };
Thumb g_thumbs[kThumbs];
int g_thumb_count;
char g_thumb_error[160];

void thumb_failed(const char* kind, const char* key, const char* why) { snprintf(g_thumb_error, sizeof g_thumb_error, "%.16s %.16s: %s", kind ? kind : "(none)", key ? key : "(none)", why); }

int paint_thumb(uint64_t key, int side) {
    StorePicture p;
    if (const char* const why = store_load(key, {}, &p)) return logf("[fotos] miniatura %016llx: %s", static_cast<Key>(key), why), kNone;
    std::unique_ptr<uint32_t[]> px(new uint32_t[static_cast<size_t>(p.w + 3) / 4 * 4 * (static_cast<size_t>(p.h + 3) / 4 * 4)]);
    const int across = (p.w + 3) / 4 * 4;
    for (int by = 0; by < (p.h + 3) / 4; by++, thread_breathe())
        for (int bx = 0; bx < (p.w + 3) / 4; bx++) {
            uint32_t some[16];
            picture_pixels(p, bx, by, some);
            for (int i = 0; i < 16; i++) px[static_cast<size_t>((by * 4 + i / 4) * across + bx * 4 + i % 4)] = times_opacity(some[i]);
        }
    const int longest = std::max(p.w, p.h), w = std::max(1, p.w * side / longest), h = std::max(1, p.h * side / longest), left = (side - w) / 2, top = (side - h) / 2;
    std::vector<uint32_t> out(static_cast<size_t>(side) * static_cast<size_t>(side));
    for (int y = 0; y < h; y++, thread_breathe())
        for (int x = 0; x < w; x++) {
            const int x0 = x * p.w / w, y0 = y * p.h / h, x1 = std::max(x0 + 1, (x + 1) * p.w / w), y1 = std::max(y0 + 1, (y + 1) * p.h / h);
            uint32_t sum[4] = {}, n = 0, c = 0;
            for (int v = y0; v < y1; v++)
                for (int u = x0; u < x1; u++, n++)
                    for (int k = 0; k < 4; k++) sum[k] += px[static_cast<size_t>(v * across + u)] >> 8 * k & 255;
            for (int k = 0; k < 4; k++) c |= (sum[k] + n / 2) / n << 8 * k;
            out[static_cast<size_t>((top + y) * side + left + x)] = c;
        }
    return host_image_make(-1, out.data(), side, side);
}

bool hex_key(const char* s, size_t letters, uint64_t* out) {
    *out = 0;
    for (size_t i = 0; i < letters; i++) {
        const char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        *out = *out << 4 | static_cast<uint64_t>(c <= '9' ? c - '0' : c - 'a' + 10);
    }
    return !s[letters];
}
uint64_t vehicle_picture(uint64_t model) {
    for (const char *n = vehicle_names(), *end; *n; n = end + 1) {
        end = strchr(n, '\n');
        const std::string name(n, end);
        if (name64(name.c_str()) != model) continue;
        const char* const odd = odd_picture(name.c_str());
        return name64(("GRID_SML_L_VEH_" + (odd ? std::string(odd) : name)).c_str());
    }
    return 0;
}
int thumb_get(const char* kind, const char* key, int size) {
    uint64_t number = 0, picture = 0;
    const size_t letters = key ? text_size(key, 16) : 0;
    const bool vehicle = kind && !strcmp(kind, "vehicle"), ped = kind && !strcmp(kind, "ped"), weapon = kind && !strcmp(kind, "weapon");
    const char* why = nullptr;
    if (!vehicle && !ped && !weapon) why = "no pictures of that kind (vehicle, weapon and ped so far)";
    else if ((letters != 8 && letters != 16) || !hex_key(key, letters, &number)) why = "a key is 8 or 16 lower-case hex digits, as catalogGet gives it";
    else if (size < 16 || size > 1024) why = "a size is 16 to 1024 pixels";
    else picture = vehicle ? vehicle_picture(number) : ped ? thing_picture(number) : letters == 8 ? item_picture(static_cast<uint32_t>(number)) : 0;
    if (!why && !picture) why = ped ? "the game has pictures of its animals only" : "the game has no picture of it";
    const Lock lock;
    if (why) return thumb_failed(kind, key, why), kNone;
    const int side = std::min(size, kThumbSide);
    for (int i = 0; i < g_thumb_count; i++) {
        const Thumb& t = g_thumbs[i];
        if (t.key == picture && t.side == side) return t.id == kNone ? thumb_failed(kind, key, "its picture could not be read") : void(), t.id;
    }
    if (g_thumb_count == kThumbs) return thumb_failed(kind, key, "too many pictures"), kNone;
    g_thumbs[g_thumb_count++] = {picture, side, kStillMaking};
    return start(), kStillMaking;
}
int thumb_error(char* out, int cap) { const Lock lock; return give_text(g_thumb_error, out, cap); }

struct Swap {
    int id;
    uint32_t owner;
    uint64_t key;
    StorePiece piece;
    std::vector<uint64_t> keys;
    bool gone;
};
struct Answer { uint64_t key, texture; int w, h; std::vector<uint8_t> blocks; bool told; };
std::vector<std::unique_ptr<Swap>> g_swaps;
std::vector<std::unique_ptr<Answer>> g_answers;
int g_next_id;

uint64_t make_answer(uint64_t theirs, void* user) {
    Answer& a = *static_cast<Answer*>(user);
    if (a.texture || a.blocks.empty()) return a.texture;
    const int w = ui::tex_field<uint16_t>(theirs, ui::kTexWidth), h = ui::tex_field<uint16_t>(theirs, ui::kTexHeight);
    const bool same = a.w * h == a.h * w;
    if (same) a.texture = ui::texture_like(theirs, a.blocks.data(), a.w, a.h);
    if (!a.told) a.told = true, logf("[fotos] textura %016llx: %s, %d x %d, la del juego %d x %d", static_cast<Key>(a.key), a.texture ? "cambiada" : "no se puede cambiar", a.w, a.h, w, h);
    return a.blocks = {}, a.texture;
}
void give(uint64_t key, int w, int h, std::vector<uint8_t> blocks) {
    Answer* a = nullptr;
    for (const auto& one : g_answers) a = one->key == key ? one.get() : a;
    if (!a) g_answers.push_back(std::make_unique<Answer>(Answer{key, 0, 0, 0, {}, false})), a = g_answers.back().get();
    ui::texture_drop(a->texture);
    a->texture = 0, a->w = w, a->h = h, a->blocks = std::move(blocks);
    if (!ui::tile_swap(key, &make_answer, a)) logf("[fotos] textura %016llx: el juego no la tiene, o hay demasiadas cambiadas", static_cast<Key>(key));
}
template <class Pixel> std::vector<uint8_t> to_blocks(int w, int h, Pixel pixel) {
    std::vector<uint8_t> out(static_cast<size_t>((w + 3) / 4) * static_cast<size_t>((h + 3) / 4) * 16);
    uint8_t* to = out.data();
    for (int y = 0; y < h; y += 4, thread_breathe())
        for (int x = 0; x < w; x += 4, to += 16) {
            uint32_t px[16];
            for (int i = 0; i < 16; i++) px[i] = pixel(std::min(x + i % 4, w - 1), std::min(y + i / 4, h - 1));
            ui::bc7_encode(px, to);
        }
    return out;
}
void read_picture(uint64_t key, const std::string& file) {
    int w = 0, h = 0;
    uint32_t* const px = web::picture_decode(file, &w, &h, &thread_breathe);
    if (!px) return logf("[fotos] textureReplace: la imagen para %016llx no se entiende", static_cast<Key>(key));
    std::vector<uint8_t> blocks = to_blocks(w, h, [&](int x, int y) {
        const uint32_t p = px[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
        return times_opacity((p & 0xff00ff00u) | (p & 255) << 16 | (p >> 16 & 255));
    });
    free(px);
    give(key, w, h, std::move(blocks));
}
void read_pieces(const std::vector<Swap*>& all) {
    std::vector<uint64_t> keys;
    std::vector<const StorePiece*> pieces;
    for (Swap* const s : all) {
        if (s->key) continue;
        const std::vector<uint64_t> some = store_within(s->piece);
        keys.insert(keys.end(), some.begin(), some.end()), pieces.push_back(&s->piece);
        const Lock lock;
        s->keys.clear();
    }
    std::sort(keys.begin(), keys.end()), keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    for (const uint64_t key : keys) {
        StorePicture was, now;
        if (store_load(key, {}, &was) || store_load(key, pieces, &now) || was.blocks == now.blocks) continue;
        for (Swap* const s : all) {
            const std::vector<uint64_t> some = s->key ? std::vector<uint64_t>() : store_within(s->piece);
            const Lock lock;
            if (std::find(some.begin(), some.end(), key) != some.end()) s->keys.push_back(key);
        }
        if (now.bc7) { give(key, now.w, now.h, std::move(now.blocks)); continue; }
        uint32_t some[16];
        int which = -1;
        give(key, now.w, now.h, to_blocks(now.w, now.h, [&](int x, int y) {
            if (const int n = y / 4 * ((now.w + 3) / 4) + x / 4; n != which) picture_pixels(now, x / 4, y / 4, some), which = n;
            return times_opacity(some[y % 4 * 4 + x % 4]);
        }));
    }
}
void do_swaps() {
    std::vector<Swap*> all;
    bool pieces = false;
    {
        const Lock lock;
        g_swaps.erase(std::remove_if(g_swaps.begin(), g_swaps.end(), [](const std::unique_ptr<Swap>& s) { return s->gone; }), g_swaps.end());
        for (const auto& s : g_swaps) all.push_back(s.get()), pieces = pieces || !s->key;
    }
    for (Swap* const s : all)
        if (s->key && !s->piece.bytes.empty()) read_picture(s->key, s->piece.bytes), s->piece.bytes = {};
    if (pieces && !store_open()) read_pieces(all);
    for (const auto& a : g_answers) {
        bool wanted = false;
        for (const Swap* const s : all) wanted = wanted || std::find(s->keys.begin(), s->keys.end(), a->key) != s->keys.end();
        if (!wanted) ui::tile_restore(a->key), ui::texture_drop(a->texture), a->texture = 0, a->blocks = {};
    }
}
void do_thumbs() {
    for (int i = 0;; i++) {
        Thumb t;
        {
            const Lock lock;
            if (i >= g_thumb_count) return;
            t = g_thumbs[i];
        }
        if (t.id != kStillMaking) continue;
        const int id = store_open() ? kNone : paint_thumb(t.key, t.side);
        const Lock lock;
        g_thumbs[i].id = id;
    }
}
void work() {
    for (;;) {
        {
            const Lock lock;
            if (!g_changed) return void(g_working = false);
            g_changed = false;
        }
        do_thumbs(), do_swaps();
    }
}

int add(std::unique_ptr<Swap> s) {
    const Lock lock;
    const int id = s->id = ++g_next_id;
    return g_swaps.push_back(std::move(s)), start(), id;
}
bool is_ui_store(const char* store) {
    constexpr char kName[] = "ttdb_ui.ttpf";
    const size_t n = store ? text_size(store, 300) : 0;
    return !store || (n <= 300 && n >= sizeof kName - 1 && !strcasecmp(store + n - (sizeof kName - 1), kName));
}
int swap_add(const char* store, uint64_t offset, uint32_t, uint32_t size, const void* bytes) {
    if (!bytes || !size || size > kMostPiece) return 0;
    const int64_t at = is_ui_store(store) ? gamestore_place(offset) : -1;
    if (at < 0) return logf("[fotos] textureSwapAdd %llx: %s", static_cast<Key>(offset), is_ui_store(store) ? "ahi no empieza ningun trozo del almacen" : "en PS5 solo se puede con ttdb_ui.ttpf"), 0;
    return add(std::make_unique<Swap>(Swap{0, who() & 0xff, 0, {static_cast<uint64_t>(at), std::string(static_cast<const char*>(bytes), size)}, {}, false}));
}
int replace(const char* store, uint64_t key, const char* png) {
    wchar_t wide[kPathMax];
    char local[kPathMax];
    VfsStat there;
    size_t size = 0;
    int w = 0, h = 0, was_w = 0, was_h = 0;
    const auto refuse = [&](const char* why) { return logf("[fotos] textureReplace %016llx: %s", static_cast<Key>(key), why), 0; };
    if (!good_text(store, 300) || !good_text(png, kPathMax - 1) || !tile_known(key)) return refuse("el juego no tiene esa textura");
    if (MultiByteToWideChar(CP_UTF8, 0, png, -1, wide, kPathMax) <= 0 || !local_path(wide, local, sizeof local) || !vfs_stat(local, &there) || there.size > kMostFile) return refuse("no esta la imagen");
    char* const bytes = vfs_load(local, &size);
    std::string file = bytes ? std::string(bytes, size) : std::string();
    free(bytes);
    if (!web::picture_size(file, &w, &h)) return refuse("la imagen no se entiende");
    if (store_size(key, &was_w, &was_h) && (was_w != w || was_h != h)) return refuse("la imagen no mide lo que la textura");
    return add(std::make_unique<Swap>(Swap{0, who() & 0xff, key, {0, std::move(file)}, {key}, false}));
}
int swap_remove(int id) {
    const Lock lock;
    for (const auto& s : g_swaps)
        if (id && s->id == id && !s->gone) return s->gone = true, start(), 1;
    return 0;
}
int swap_reads(int id) {
    const Lock lock;
    for (const auto& s : g_swaps) {
        if (!id || s->id != id || s->gone) continue;
        int n = 0;
        for (const uint64_t key : s->keys) n += std::max(0, ui::tile_answers(key));
        return n;
    }
    return -1;
}

const Row kTable[] = {
    VP_ROW_AS("thumbGet", thumb_get), VP_ROW_AS("thumbGetError", thumb_error), VP_ROW_AS("textureSwapAdd", swap_add), VP_ROW_AS("textureSwapRemove", swap_remove),
    VP_ROW_AS("textureReplace", replace), VP_ROW_AS("textureSwapReads", swap_reads),
};

}

void pictures_forget(const Gone& g) {
    const uint32_t mod = guard_at(g.base);
    const Lock lock;
    bool any = false;
    for (const auto& s : g_swaps)
        if (mod && s->owner == mod && !s->gone) s->gone = any = true;
    if (any) start();
}

const Family kPictureFamily = {table_of(kTable), nullptr, &ui::swaps_frame};

}
}
