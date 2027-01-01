#include "pc_props.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "../../host/core/heaps.h"
#include "../../host/core/props.h"
#include "../../host/ui/bc7.h"
#include "../../host/ui/own_tex.h"
#include "../../host/ui/texobj.h"
#include "../../payload/convert/reuse.h"
#include "../web/picture.h"
#include "../win32/pcimage.h"
#include "abi.h"
#include "host_api.h"
#include "host_home.h"
#include "host_phone.h"
#include "host_slots.h"
#include "pc_world.h"

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));

bool g_pc_props_due;

namespace {

PcPropsCount g_count;

template <class T> uint64_t address(const T* p) { return reinterpret_cast<uint64_t>(p); }
template <class T> void put(uint64_t to, const T& v) { memcpy(reinterpret_cast<void*>(to), &v, sizeof v); }
template <class T> bool peek(uint64_t from, T* out) {
    if (!host_readable(from, sizeof(T))) return false;
    memcpy(out, reinterpret_cast<const void*>(from), sizeof(T));
    return true;
}

uint64_t mark_of(const void* from, size_t n) {
    constexpr uint64_t kBegin = 0xCBF29CE484222325ull, kStep = 0x100000001B3ull;
    const uint8_t* const p = static_cast<const uint8_t*>(from);
    uint64_t h = kBegin ^ n;
    for (size_t i = 0; i < n; i += 8) {
        uint64_t v = 0;
        memcpy(&v, p + i, n - i < 8 ? n - i : 8);
        h = (h ^ v) * kStep, h ^= h >> 32;
    }
    return h;
}

constexpr int kMostBuffers = 512;
constexpr uint32_t kWord = 4, kPieceList = 1u << 31, kMostVertices = 1 << 16, kListHead = 3;
constexpr uint32_t kMainHeap = 2;
constexpr uint32_t kUseBits = 3;
constexpr uint32_t kDrawn = 8, kPcRaw = 0x80;

struct alignas(16) Buffer {
    uint64_t type;
    uint32_t count;
    uint16_t stride, marks, kind, watched;
    uint32_t unknown;
    uint64_t data, more, view, unknown2;
    uint64_t pc_raw;
};
static_assert(sizeof(Buffer) == 0x40 && offsetof(Buffer, marks) == 0xE && offsetof(Buffer, data) == 0x18 && offsetof(Buffer, view) == 0x28 && offsetof(Buffer, pc_raw) == 0x38, "bufer");
struct Source { uint64_t from, bytes, given; };
struct Counts { uint32_t pieces, triangles, vertices; };
struct Made { uint64_t mark; uint32_t words, use, marks, access; Counts was, now; };

void keep(Buffer*) { __atomic_fetch_add(&g_count.kept, 1, __ATOMIC_RELAXED); }
void (*const kKept[])(Buffer*) = {nullptr, nullptr, &keep, &keep, &keep};
constexpr int kFirstOfClass = 2;

Buffer g_buffers[kMostBuffers];
Made g_made[kMostBuffers];
int g_buffer_count;

bool same(const Counts& a, const Counts& b) { return !memcmp(&a, &b, sizeof a); }
Counts counts_of(const uint32_t* list) { return {list[0] & 0xFFFF, list[1], list[2]}; }

bool is_list(const uint32_t* words, uint32_t n) {
    constexpr uint32_t kSmall = 1 << 23;
    return n >= kListHead && words[0] & kPieceList && words[1] && words[2] && words[1] < kSmall && words[2] < kSmall;
}

uint64_t show_raw(int i) {
    g_buffers[i].pc_raw = address(&g_buffers[i]);
    g_pc_props_due = true;
    return address(&g_buffers[i]);
}

uint64_t make_buffer(uint32_t count, uint32_t stride, uint32_t use, const uint64_t* data, uint32_t marks, uint32_t access) {
    uint64_t from[2];
    g_count.refused++;
    if (!data || !peek(address(data), &from) || stride != kWord || !count || from[1] != uint64_t{count} * kWord || !host_readable(from[0], from[1])) return 0;
    const uint32_t* const words = reinterpret_cast<const uint32_t*>(from[0]);
    const Made asked = {mark_of(words, from[1]), count, use & kUseBits, marks, access & kUseBits, {}, {}};
    for (int i = 0; i < g_buffer_count; i++) {
        const Made& m = g_made[i];
        if (m.mark == asked.mark && m.words == count && m.use == asked.use && m.marks == marks && m.access == asked.access) return g_count.refused--, g_count.reused++, show_raw(i);
    }
    if (g_buffer_count == kMostBuffers || !(asked.use & kMainHeap)) return 0;
    std::vector<uint32_t> list;
    Made made = asked;
    Source source = {from[0], from[1], 0};
    if (is_list(words, count)) {
        if (const char* const why = convert::pieces(words, count, kMostVertices, &list)) return logf("[pe] modelos propios: una lista de trozos no vale: %s", why), 0;
        source = {address(list.data()), list.size() * kWord, 0};
        made.was = counts_of(words), made.now = counts_of(list.data());
    }
    if (!props_buffer_room(source.bytes)) return logf("[pe] modelos propios: no hay memoria del juego para %llu KB", static_cast<unsigned long long>(source.bytes >> 10)), 0;
    Buffer& b = g_buffers[g_buffer_count];
    b = {};
    b.type = address(&kKept[kFirstOfClass]);
    using Make = bool(Buffer*, uint32_t count, uint32_t stride, uint32_t use, const Source*, uint32_t marks, uint32_t access);
    if (!reinterpret_cast<Make*>(props_game().make_buffer)(&b, static_cast<uint32_t>(source.bytes / kWord), kWord, made.use, &source, (marks & ~kPcRaw) | kDrawn, made.access) || !b.data || !b.view) return 0;
    g_made[g_buffer_count] = made;
    g_count.refused--, g_count.buffers++, g_count.bytes += source.bytes, g_count.mended += !same(made.was, made.now);
    return show_raw(g_buffer_count++);
}

constexpr uint64_t kMostConstants = 4096;
constexpr int kMostUnsent = 64;
struct Unsent { const void* at; size_t bytes; } g_unsent[kMostUnsent];
int g_unsent_count;

void send() {
    for (int i = 0; i < g_unsent_count; i++) ui::tex_publish(g_unsent[i].at, g_unsent[i].bytes);
    g_unsent_count = 0;
}
uint64_t* take_constants(uint64_t* out, uint64_t bytes) {
    out[0] = out[1] = 0;
    void* const at = bytes <= kMostConstants ? props_constants(bytes) : nullptr;
    if (!at) return out;
    memset(at, 0, bytes);
    if (g_unsent_count == kMostUnsent) send();
    g_unsent[g_unsent_count++] = {at, bytes};
    g_pc_props_due = true;
    return out[0] = address(at), out;
}

constexpr int kMostPictures = 128;
constexpr uint32_t kWaiting = 1, kFailed = 6, kReady = 9;
constexpr uint32_t kStarted = 4;
constexpr uint32_t kLeastSide = 64, kMostSide = 2048, kPage = 4096;
constexpr uint64_t kMostFile = 32 << 20;
constexpr size_t kRow = 0x108, kRowNumber = 0x90, kListCount = 0x3B9C, kListRows = 0x3BA0;
constexpr size_t kStoreItems = 0x38, kStoreStep = 0x40, kStoreCount = 0x44;
constexpr size_t kView = 0x28, kViewAt = 0x60, kViewOwner = 0x68, kLoadedInParts = 0x44;
constexpr uint8_t kLoadedInPartsBit = 0x40;
constexpr uint32_t kColour = 0xC8E8C282;
constexpr uint32_t kCardFormatMask = 0x1FF, kPlainFormats[] = {ui::kCardBc1, 171, ui::kCardBc3, ui::kCardBc7};

struct Request { uint64_t name, text[2], bytes; uint32_t length, unknown; };
static_assert(offsetof(Request, bytes) == 0x18 && offsetof(Request, length) == 0x20, "peticion");
struct Picture {
    alignas(16) uint8_t object[ui::kOwnObject];
    uint64_t item[7], texture;
    uint32_t* card;
    std::string* file;
    uint64_t name, mark;
    bool settled;
};
Picture g_pictures[kMostPictures];
uint64_t g_items[kMostPictures];
alignas(16) uint8_t g_rows[kMostPictures][kRow], g_list[kListRows + 8];
int g_picture_count;
bool g_painting;
uint64_t g_image;

uint64_t picture_name(uint32_t, const char* name) { return name ? mark_of(name, strlen(name)) : 0; }
uint64_t* picture_text(uint64_t* out, const char*, uint64_t) { return out; }

void set_state(int n, uint32_t s) { __atomic_store_n(reinterpret_cast<uint32_t*>(g_rows[n]), s, __ATOMIC_RELEASE); }

uint32_t g_since;
void rest() {
    constexpr uint32_t kSlice = 1;
    if (host_ms() - g_since < kSlice) return;
    host_wait(0), g_since = host_ms();
}

uint32_t to_paint(uint32_t rgba) {
    const uint32_t a = rgba >> 24;
    const auto part = [&](int at) { return a == 255 ? rgba >> at & 255 : ((rgba >> at & 255) * a + 127) / 255; };
    return a << 24 | part(0) << 16 | part(8) << 8 | part(16);
}
void to_blocks(const uint32_t* px, uint32_t side, uint8_t* out) {
    for (uint32_t by = 0; by < side / 4; by++) {
        for (uint32_t bx = 0; bx < side / 4; bx++) {
            uint32_t block[16];
            for (uint32_t i = 0; i < 16; i++) block[i] = to_paint(px[(by * 4 + i / 4) * side + bx * 4 + i % 4]);
            ui::bc7_encode(block, out + ui::block16_offset(bx, by, side));
        }
        rest();
    }
    for (uint32_t at = 0; at < side * side; at += kPage) ui::tex_publish(out + at, kPage), rest();
}

const char* paint(Picture* p) {
    int w = 0, h = 0;
    if (!web::picture_size(*p->file, &w, &h)) return "no se entiende";
    const uint32_t side = static_cast<uint32_t>(w);
    if (w != h || side < kLeastSide || side > kMostSide || side & (side - 1)) return "tiene que ser cuadrada, y de 64 a 2048 de lado";
    const size_t bytes = side * side;
    if (!props_work_room(web::picture_room(*p->file), bytes + kPage)) return "no hay memoria para abrirla";
    uint32_t* const px = web::picture_decode(*p->file, &w, &h, &rest);
    if (!px) return "no se entiende";
    uint32_t card[ui::kCardWords];
    const char* why = nullptr;
    uint8_t* block = nullptr;
    if (!ui::own_tex_blank(p->object, card)) why = "no esta la textura que se copia";
    else if (!props_room(bytes + kPage) || !(block = static_cast<uint8_t*>(props_game().take(bytes + kPage)))) why = "no hay memoria del juego";
    else if (!(p->card = props_card())) why = "no quedan fichas del juego", free(block);
    else {
        uint8_t* const pixels = reinterpret_cast<uint8_t*>((address(block) + kPage - 1) & ~uint64_t{kPage - 1});
        to_blocks(px, side, pixels);
        ui::card_blocks(card, address(pixels), side, ui::kCardBc7);
        memcpy(p->card, card, sizeof card), ui::tex_publish(p->card, sizeof card);
        const uint64_t o = address(p->object);
        put(o + kView, o + kViewAt), put(o + kViewOwner, o), put(o + ui::kTexCard, address(p->card)), put(o + ui::kTexPixels, address(pixels));
        put(o + ui::kTexWidth, static_cast<uint16_t>(side)), put(o + ui::kTexHeight, static_cast<uint16_t>(side)), put(o + ui::kTexBytes, static_cast<uint32_t>(bytes));
        p->object[kLoadedInParts] &= static_cast<uint8_t>(~kLoadedInPartsBit);
        g_count.bytes += bytes + kPage;
    }
    free(px);
    return why;
}

void paint_loop() {
    constexpr uint32_t kQuiet = 30;
    for (;;) pc_props_paint(), host_wait(kQuiet);
}

uint32_t start_picture(uint64_t list, int32_t* index, const Request* asked) {
    *index = -1;
    Request r;
    if (list != address(g_list) || !peek(address(asked), &r) || !r.length || r.length > kMostFile || !host_readable(r.bytes, r.length)) return 0;
    const uint64_t mark = mark_of(reinterpret_cast<const void*>(r.bytes), r.length);
    for (int n = 0; n < g_picture_count; n++)
        if (g_pictures[n].name == r.name && g_pictures[n].mark == mark) return *index = n, kStarted;
    if (g_picture_count == kMostPictures || (!g_painting && !(g_painting = host_start_script(&paint_loop, true)))) return 0;
    const int n = g_picture_count;
    Picture& p = g_pictures[n];
    const bool fits = props_work_room(r.length, 0);
    p.name = r.name, p.mark = mark, p.file = fits ? new std::string(reinterpret_cast<const char*>(r.bytes), r.length) : nullptr;
    p.texture = address(p.object), p.item[6] = address(&p.texture), g_items[n] = address(p.item);
    put(address(g_rows[n]) + kRowNumber, static_cast<uint32_t>(n)), set_state(n, fits ? kWaiting : kFailed);
    if (!fits) g_count.failed++, logf("[pe] modelos propios: la imagen %d no se puede: no hay memoria para guardar sus %u KB", n, r.length >> 10);
    g_picture_count = n + 1;
    put(address(g_list) + kListCount, static_cast<uint32_t>(n + 1)), put(g_image + kPcTextures + kStoreCount, static_cast<uint32_t>(n + 1));
    return *index = n, kStarted;
}

constexpr size_t kGroup = 0x10, kMaterials = 0x10, kFilled = 0x10, kSlotCount = 4, kSlots = 0x50, kSlotSize = 16;
struct Slot { uint32_t names[2]; uint16_t place; uint8_t unknown[2], kind; };

uint8_t find_slot(uint64_t design, uint32_t name, uint8_t kind) {
    uint8_t count;
    uint64_t slots;
    if (!peek(design + kSlotCount, &count) || !peek(design + kSlots, &slots) || !count || !host_readable(slots, count * kSlotSize)) return 0;
    for (int which = 0; which < 2; which++)
        for (int i = 0; i < count; i++) {
            Slot s;
            memcpy(&s, reinterpret_cast<const void*>(slots + static_cast<size_t>(i) * kSlotSize), sizeof s);
            if (s.names[which] == name && s.kind == kind) return static_cast<uint8_t>(i + 1);
        }
    return 0;
}

struct Material { uint64_t at, about, design, filled; };
bool first_material(uint64_t group, Material* m) {
    uint64_t list;
    return peek(group + kMaterials, &list) && peek(list, &m->at) && peek(m->at, &m->about) && peek(m->about, &m->design) && peek(m->at + kFilled, &m->filled);
}

constexpr size_t kDrawnModel = 8;
bool copied_is_plain(uint64_t group, uint32_t name) {
    constexpr int kRecent = 16;
    uint64_t recent[kRecent];
    Material mine, theirs;
    if (!first_material(group, &mine)) return false;
    const int count = pc_world_drawn(recent, kRecent);
    for (int i = 0; i < count; i++) {
        uint64_t model, other, picture, card, slots;
        if (!peek(recent[i] + kDrawnModel, &model) || !peek(model + kGroup, &other) || other == group || !first_material(other, &theirs)) continue;
        if (theirs.at == mine.at || theirs.about != mine.about) continue;
        const uint8_t slot = find_slot(theirs.design, name, 0);
        uint16_t place;
        uint32_t words[2];
        if (!slot || !peek(theirs.design + kSlots, &slots) || !peek(slots + (slot - 1u) * kSlotSize + offsetof(Slot, place), &place)) return false;
        if (!peek(theirs.filled + place * 8u, &picture) || picture >> 63 || !peek(picture + 0x18, &card) || !peek(card, &words)) return false;
        const uint32_t format = words[1] >> ui::kFormatAt & kCardFormatMask;
        for (const uint32_t f : kPlainFormats) if (f == format) return true;
        return false;
    }
    return false;
}

constexpr size_t kAhead = 0x2000;
struct Note { uint64_t list; uint16_t pieces, triangles; uint32_t rest; };
constexpr uint32_t kNoteVertices = 0x7FFFFF00;

void right_notes(uint64_t group) {
    constexpr uint64_t kPageMask = 0xFFF;
    if (!host_readable(group - sizeof(Note), sizeof(Note))) return;
    for (size_t off = sizeof(Note); off <= kAhead; off += 8) {
        const uint64_t at = group - off;
        if ((at & kPageMask) == kPageMask - 7 && !host_readable(at, 8)) return;
        Note n;
        memcpy(&n, reinterpret_cast<const void*>(at), sizeof n);
        const uint64_t place = n.list - address(g_buffers);
        if (n.list < address(g_buffers) || place % sizeof(Buffer) || place / sizeof(Buffer) >= static_cast<uint64_t>(g_buffer_count)) continue;
        const Made& m = g_made[place / sizeof(Buffer)];
        if (same(m.was, m.now) || n.pieces != m.was.pieces || n.triangles != m.was.triangles || (n.rest & kNoteVertices) >> 8 != m.was.vertices) continue;
        n.pieces = static_cast<uint16_t>(m.now.pieces), n.triangles = static_cast<uint16_t>(m.now.triangles), n.rest = (n.rest & ~kNoteVertices) | m.now.vertices << 8;
        memcpy(reinterpret_cast<void*>(at), &n, sizeof n), g_count.notes++;
    }
}

constexpr int kMostFresh = 8;
constexpr uint32_t kLooks = 256;
struct Fresh { uint64_t group; uint32_t looks; } g_fresh[kMostFresh];
int g_next_fresh;

void look_again(uint64_t group) {
    g_pc_props_due = true;
    for (Fresh& f : g_fresh) if (f.group == group) return void(f.looks = kLooks);
    g_fresh[g_next_fresh] = {group, kLooks}, g_next_fresh = (g_next_fresh + 1) % kMostFresh;
}

void set_picture(uint64_t group, uint32_t name, uint64_t texture) {
    if (!group) return;
    for (int n = 0; n < g_picture_count; n++) {
        Picture& p = g_pictures[n];
        if (address(p.object) != texture || p.settled || !p.card) continue;
        p.settled = true;
        if (name != kColour || copied_is_plain(group, name)) continue;
        p.card[1] += 1u << ui::kFormatAt;
        ui::tex_publish(p.card, sizeof(uint32_t) * ui::kCardWords);
    }
    look_again(group);
    reinterpret_cast<void (*)(uint64_t, uint32_t, uint64_t)>(props_game().set_picture)(group, name, texture);
}

}

void pc_props_paint() {
    for (int n = 0; n < g_picture_count; n++) {
        Picture& p = g_pictures[n];
        uint8_t object[ui::kOwnObject];
        uint32_t card[ui::kCardWords];
        if (!p.file || !ui::own_tex_blank(object, card)) continue;
        g_since = host_ms();
        const char* const why = paint(&p);
        delete p.file, p.file = nullptr;
        if (why) g_count.failed++, logf("[pe] modelos propios: la imagen %d no se puede: %s", n, why);
        else g_count.pictures++;
        set_state(n, why ? kFailed : kReady);
    }
}

void pc_props_read(uint64_t from, uint64_t n) {
    send();
    const uint64_t place = from - address(g_buffers);
    if (n == 8 && from >= address(g_buffers) && place < sizeof g_buffers && place % sizeof(Buffer) == offsetof(Buffer, pc_raw)) g_buffers[place / sizeof(Buffer)].pc_raw = 0;
    g_pc_props_due = false;
    for (Fresh& f : g_fresh) if (f.looks) right_notes(f.group), g_pc_props_due |= --f.looks != 0;
    for (int i = 0; i < g_buffer_count && !g_pc_props_due; i++) g_pc_props_due = g_buffers[i].pc_raw != 0;
}

const PcPropsCount& pc_props_count() { return g_count; }

bool pc_props_knows(uint32_t rva) {
    switch (rva) {
    case kPcMakeBuffer: case kPcTakeConstants: case kPcSetPicture: case kPcFindSlot: case kPcPictureName: case kPcPictureText: case kPcPictureStart:
    case kPcPicturesCode: case kPcTexturesCode:
        props_use({VP_INDOORS_MAKE_BUFFER, VP_INDOORS_SET_PICTURE, VP_INDOORS_CARDS, VP_INDOORS_TAKE_CONSTANTS, VP_INDOORS_CONSTANTS,
                   VP_LOCK_TAKE_FN, VP_LOCK_RELEASE_FN, &host_readable, *reinterpret_cast<void* (**)(size_t)>(VP_SLOT_malloc)});
        return props_known();
    default: return true;
    }
}
uint64_t pc_props_call(PcCall which) {
    switch (which) {
    case PcCall::MakeBuffer: return reinterpret_cast<uint64_t>(&Ms<&make_buffer>::call);
    case PcCall::TakeConstants: return reinterpret_cast<uint64_t>(&Ms<&take_constants>::call);
    case PcCall::SetPicture: return reinterpret_cast<uint64_t>(&Ms<&set_picture>::call);
    case PcCall::FindSlot: return reinterpret_cast<uint64_t>(&Ms<&find_slot>::call);
    case PcCall::PictureName: return reinterpret_cast<uint64_t>(&Ms<&picture_name>::call);
    case PcCall::PictureText: return reinterpret_cast<uint64_t>(&Ms<&picture_text>::call);
    case PcCall::PictureStart: return reinterpret_cast<uint64_t>(&Ms<&start_picture>::call);
    default: return 0;
    }
}
void pc_props_install(uint64_t base) {
    if (!props_known()) return;
    g_image = base;
    put(address(g_list) + kListRows, address(g_rows)), put(base + kPcPictures, address(g_list));
    memset(reinterpret_cast<void*>(base + kPcTextures), 0, kPcTexturesSize);
    put(base + kPcTextures + kStoreItems, address(g_items)), put(base + kPcTextures + kStoreStep, static_cast<uint32_t>(sizeof g_items[0]));
    pc_known(kPcPictures, sizeof(uint64_t)), pc_known(kPcTextures, kPcTexturesSize);
}

}
}
