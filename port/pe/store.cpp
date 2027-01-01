// Based on ViceHook (MIT). See THIRD-PARTY.md.
#include "store.h"

#include <string.h>

#include <algorithm>

#include "gamestore.h"
#include "thread.h"
#include "vfs.h"
#include "vfs_disk.h"
#include "win.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wsign-compare"
#include "../../ref/vicehook/src/ttpf.cpp"
#pragma clang diagnostic pop

namespace vp {
namespace pe {
namespace {

constexpr char kPath[] = "data/ttdb/ui/ttdb_ui.ttpf";
constexpr uint32_t kHead = 16, kRow = 16, kKey = 8, kPage = 4096, kPageMask = 0x1fffff, kMostRows = 1u << 20, kPiece = 64u << 10, kMostSide = 4096;
constexpr uint64_t kMostBytes = 32u << 20;

struct Texture { uint64_t key; uint32_t d0, d1, page; };
struct Shape { ttpf::Place place; unsigned block, mode; bool bc7; uint64_t at; };
std::vector<Texture> g_rows;
int g_file = -1;
uint64_t g_body;

bool read(uint64_t at, uint8_t* out, size_t n) {
    for (size_t done = 0; done < n; thread_breathe()) {
        const size_t some = std::min<size_t>(kPiece, n - done);
        if (disk_read(g_file, at + done, out + done, some) != static_cast<int64_t>(some)) return false;
        done += some;
    }
    return true;
}
const Texture* find(uint64_t key) {
    const auto at = std::lower_bound(g_rows.begin(), g_rows.end(), key, [](const Texture& t, uint64_t k) { return t.key < k; });
    return at != g_rows.end() && at->key == key ? &*at : nullptr;
}
bool shape_of(const Texture& t, Shape* out) {
    const uint32_t w = (t.d0 & 0x3fff) + 1, h = (t.d0 >> 14 & 0x3fff) + 1, apart = t.d1 & 7, levels = std::max<uint32_t>((t.d0 >> 28) + apart, 1);
    const uint32_t format = t.d1 >> 3 & 0x7f, layers = t.d1 >> 10 & 0x7ff, flat = t.d1 >> 21 & 3, mode = t.d1 >> 24 & 15;
    const bool bc1 = format >= 70 && format <= 72, bc7 = format >= 97 && format <= 99;
    uint64_t whole = 0;
    if ((!bc1 && !bc7) || layers || flat != 1 || mode > 3 || w > kMostSide || h > kMostSide) return false;
    *out = {{}, bc7 ? 16u : 8u, mode, bc7, 0};
    if (!ttpf::mipLevel0(out->block, mode, w, h, levels, apart, &out->place, &whole) || out->place.len > kMostBytes) return false;
    return out->at = uint64_t{t.page} * kPage + out->place.off, true;
}
const char* open() {
    VfsStat s;
    uint8_t head[kHead];
    uint64_t index = 0;
    if (!vfs_stat(kPath, &s) || s.disk < 0 || !(disk_at(s.disk)->flags & VP_DISK_GAME)) return "the game's picture store is not there";
    gamestore_open(s.disk, s.size, &disk_read);
    if (!gamestore_has(s.disk)) return "the game's picture store has another shape";
    g_file = s.disk, g_body = gamestore_body(&index);
    if (!read(index, head, sizeof head)) return "the game's picture store cannot be read";
    uint32_t count;
    memcpy(&count, head + 8, sizeof count);
    if (!count || count > kMostRows) return "the game's picture store has another shape";
    std::vector<uint8_t> table(size_t{count} * (kRow + kKey));
    if (!read(index + kHead, table.data(), table.size())) return "the game's picture store cannot be read";
    std::vector<Texture> rows(count);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t d[3];
        memcpy(d, &table[size_t{i} * kRow], sizeof d), memcpy(&rows[i].key, &table[size_t{count} * kRow + size_t{i} * kKey], kKey);
        rows[i].d0 = d[0], rows[i].d1 = d[1], rows[i].page = d[2] & kPageMask;
    }
    std::sort(rows.begin(), rows.end(), [](const Texture& a, const Texture& b) { return a.key < b.key; });
    g_rows = std::move(rows);
    return nullptr;
}

}

void picture_pixels(const StorePicture& p, int bx, int by, uint32_t px[16]) {
    const size_t n = static_cast<size_t>(by) * static_cast<size_t>((p.w + 3) / 4) + static_cast<size_t>(bx);
    if (p.bc7) ttpf::bc7Block(&p.blocks[n * 16], px);
    else ttpf::bc1Block(&p.blocks[n * 8], px);
}

const char* store_open() {
    static const char* why;
    static bool tried;
    if (!tried) tried = true, why = open(), logf("[fotos] almacen del juego: %s", why ? why : "abierto");
    return why;
}
bool store_ready() { return !g_rows.empty(); }
bool store_size(uint64_t key, int* w, int* h) {
    const Texture* const t = find(key);
    if (t) *w = static_cast<int>(t->d0 & 0x3fff) + 1, *h = static_cast<int>(t->d0 >> 14 & 0x3fff) + 1;
    return t;
}
const char* store_load(uint64_t key, const std::vector<const StorePiece*>& pieces, StorePicture* out) {
    const Texture* const t = find(key);
    Shape s;
    if (!t) return "the game has no such picture";
    if (!shape_of(*t, &s)) return "the picture is of a kind that is not read";
    std::vector<uint8_t> raw(static_cast<size_t>(s.place.len));
    if (!read(g_body + s.at, raw.data(), raw.size())) return "the game's picture store cannot be read";
    for (const StorePiece* const p : pieces) {
        const uint64_t from = std::max(p->at, s.at), to = std::min(p->at + p->bytes.size(), s.at + raw.size());
        if (from < to) memcpy(&raw[static_cast<size_t>(from - s.at)], p->bytes.data() + (from - p->at), static_cast<size_t>(to - from));
    }
    size_t across = 0, down = 0;
    std::string why;
    thread_breathe();
    if (!ttpf::detile(s.block, raw, s.place, s.mode, out->blocks, &across, &down, &why)) return "the picture is of a kind that is not read";
    out->w = static_cast<int>(s.place.w), out->h = static_cast<int>(s.place.h), out->bc7 = s.bc7;
    return thread_breathe(), nullptr;
}
std::vector<uint64_t> store_within(const StorePiece& piece) {
    std::vector<uint64_t> keys;
    Shape s;
    for (const Texture& t : g_rows)
        if (uint64_t{t.page} * kPage < piece.at + piece.bytes.size() && shape_of(t, &s) && s.at < piece.at + piece.bytes.size() && s.at + s.place.len > piece.at) keys.push_back(t.key);
    return keys;
}

}
}
