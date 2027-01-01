#include "langpack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "label_tables.h"
#include "labels.h"

namespace vp {
namespace pe {
namespace {

constexpr int kMethods = 16, kGet = 2;
constexpr int kFiles = 4, kAsking = 2;
constexpr uint32_t kCheckedEachFrame = 1u << 16;
constexpr uint32_t kFastGroups = 128, kSlowGroups = 8;
constexpr int kPatience = 600;

uint64_t g_methods[kMethods];
Pack g_state = Pack::Looking;
PackFile g_files[kFiles];
int g_file_count;
const char* g_why[kFiles];
void (*g_log)(const char*);
void (*g_tell)(const char*);

const uint8_t* g_data;
uint8_t* g_room;
uint64_t g_read;
struct Asked { int ticket; uint64_t at; uint32_t n; } g_asked[kAsking];
const uint32_t *g_hashes, *g_offsets;
const char* g_text;
uint32_t g_count, g_checked;
uint64_t* g_entries;
uint32_t g_cursor, g_generation, g_swapped;
bool g_whole, g_by_hook;
int g_waited;

bool no_text(const void*, int, void*) { return false; }
bool get_text(const uint64_t* self, int, uint8_t* record) {
    const uint64_t i = static_cast<uint64_t>(self - g_entries);
    if (i >= g_count) return false;
    const char* const text = g_text + g_offsets[i];
    memcpy(record + 0x18, &text, sizeof text);
    return true;
}

int64_t index_of(uint32_t hash) {
    uint32_t low = 0, high = g_count;
    while (low < high) {
        const uint32_t mid = low + (high - low) / 2;
        if (g_hashes[mid] < hash) low = mid + 1;
        else high = mid;
    }
    return low < g_count && g_hashes[low] == hash ? low : -1;
}
uint64_t pick(uint32_t hash, uint64_t now) {
    if (label_entry(now)) return 0;
    const int64_t i = index_of(hash);
    if (i < 0) return 0;
    const uint64_t ours = reinterpret_cast<uint64_t>(g_entries + i);
    if (now != ours) g_swapped++;
    return ours;
}
const void* by_hook(uint32_t hash) {
    const int64_t i = index_of(hash);
    return i < 0 ? nullptr : g_entries + i;
}

void say(const char* line) {
    if (g_log) g_log(line);
}
void give_up(const char* why, const char* log_line) {
    for (int i = 0; i < g_file_count && i < kFiles; i++) g_why[i] = why;
    say(log_line);
    if (g_tell) {
        char line[200];
        snprintf(line, sizeof line, "Language pack not used: %s", why);
        g_tell(line);
    }
    for (Asked& a : g_asked)
        if (a.ticket >= 0) pack_drop(a.ticket), a.ticket = -1;
    free(g_room), free(g_entries);
    g_room = nullptr, g_entries = nullptr, g_data = nullptr;
    g_state = Pack::Off;
}

void start() {
    g_file_count = pack_files(g_files, kFiles);
    if (g_file_count <= 0) return void(g_state = Pack::None);
    if (g_file_count > 1) return give_up("there are two. Turn one off", "idioma: hay mas de un .vilang, no se pone ninguno");
    const PackFile& f = g_files[0];
    if (f.size < sizeof(PackHead) || f.size > kPackBytes) return give_up("the file is damaged", "idioma: el .vilang no tiene un tamano posible");
    if (f.memory) {
        g_data = f.memory, g_read = f.size, g_state = Pack::Checking;
        return;
    }
    g_room = static_cast<uint8_t*>(malloc(f.size));
    if (!g_room) return give_up("not enough memory", "idioma: no hay memoria para leerlo, se quedan los textos del juego");
    g_data = g_room, g_read = 0, g_state = Pack::Reading;
    for (Asked& a : g_asked) a.ticket = -1;
}

void read_more() {
    const PackFile& f = g_files[0];
    bool waiting = false;
    for (Asked& a : g_asked) {
        if (a.ticket < 0) continue;
        const void* piece = nullptr;
        const int got = pack_look(a.ticket, &piece);
        if (got == 0) { waiting = true; continue; }
        if (got < 0) return give_up("the file could not be read", "idioma: no se ha podido leer el .vilang");
        memcpy(g_room + a.at, piece, a.n);
        pack_drop(a.ticket), a.ticket = -1;
    }
    for (Asked& a : g_asked) {
        if (a.ticket >= 0 || g_read >= f.size) continue;
        const uint32_t n = f.size - g_read < kPackPiece ? static_cast<uint32_t>(f.size - g_read) : kPackPiece;
        const int ticket = pack_ask(f.disk, g_read, n);
        if (ticket < 0) break;
        a = {ticket, g_read, n}, g_read += n, waiting = true;
    }
    if (!waiting && g_read >= f.size) g_state = Pack::Checking;
}

void check() {
    const PackFile& f = g_files[0];
    PackHead h;
    memcpy(&h, g_data, sizeof h);
    if (!g_checked) {
        if (!langpack_head_good(h, f.size)) return give_up("the file is damaged", "idioma: la cabecera del .vilang no cuadra con su tamano");
        g_hashes = reinterpret_cast<const uint32_t*>(g_data + sizeof h);
        g_offsets = g_hashes + h.count;
        g_text = reinterpret_cast<const char*>(g_offsets + h.count);
        if (g_text[h.text_size - 1]) return give_up("the file is damaged", "idioma: el ultimo texto del .vilang no acaba");
        g_entries = static_cast<uint64_t*>(malloc(uint64_t{h.count} * sizeof(uint64_t)));
        if (!g_entries) return give_up("not enough memory", "idioma: no hay memoria para sus entradas, se quedan los textos del juego");
    }
    const uint32_t end = h.count - g_checked < kCheckedEachFrame ? h.count : g_checked + kCheckedEachFrame;
    const uint64_t methods = reinterpret_cast<uint64_t>(g_methods);
    for (uint32_t i = g_checked; i < end; i++) {
        if ((i && g_hashes[i] <= g_hashes[i - 1]) || !g_hashes[i]) return give_up("the file is damaged", "idioma: las etiquetas del .vilang no van en orden");
        if (g_offsets[i] >= h.text_size) return give_up("the file is damaged", "idioma: un texto del .vilang cae fuera");
        g_entries[i] = methods;
    }
    g_checked = end;
    if (g_checked < h.count) return;
    g_count = h.count;
    __atomic_thread_fence(__ATOMIC_RELEASE);
    char line[160];
    snprintf(line, sizeof line, "idioma: %s, %u textos, %llu KB en memoria", f.name, g_count, static_cast<unsigned long long>(langpack_memory() >> 10));
    say(line);
    g_state = Pack::Waiting;
}

void wait_for_game() {
    const Texts texts = texts_state();
    if (texts == Texts::There) {
        g_why[0] = "", g_state = Pack::On, g_generation = texts_generation();
        return;
    }
    if (texts == Texts::Empty && ++g_waited < kPatience) return;
    const Labels hook = labels_hook();
    if (hook == Labels::Wait) return;
    if (hook == Labels::Never) return give_up("the game's texts are not where VIModLoader expects them", "idioma: los textos del juego no son como se espera y no se puede enganchar, se quedan los suyos");
    labels_also(&by_hook);
    g_by_hook = true, g_why[0] = "", g_state = Pack::On;
    say("idioma: puesto con el enganche de la busqueda");
}

void keep_on() {
    if (g_by_hook) return;
    const uint32_t generation = texts_generation();
    if (generation != g_generation) g_generation = generation, g_whole = false, g_cursor = 0;
    if (texts_sweep(&g_cursor, g_whole ? kSlowGroups : kFastGroups, &pick) && !g_whole) {
        g_whole = true;
        char line[96];
        snprintf(line, sizeof line, "idioma: puesto en los textos cargados (%u cambiados)", g_swapped);
        say(line);
    }
}

}

bool langpack_head_good(const PackHead& h, uint64_t file_size) {
    return h.magic == kPackMagic && h.version == kPackVersion && h.count && h.count <= kPackMost && h.text_size &&
           file_size == sizeof h + uint64_t{h.count} * 8 + h.text_size;
}

void langpack_frame(void (*log)(const char*), void (*tell)(const char*)) {
    g_log = log, g_tell = tell;
    if (!g_methods[kGet]) {
        for (uint64_t& m : g_methods) m = reinterpret_cast<uint64_t>(&no_text);
        g_methods[kGet] = reinterpret_cast<uint64_t>(&get_text);
    }
    switch (g_state) {
        case Pack::Looking: return start();
        case Pack::Reading: return read_more();
        case Pack::Checking: return check();
        case Pack::Waiting: return wait_for_game();
        case Pack::On: return keep_on();
        case Pack::None:
        case Pack::Off: return;
    }
}
Pack langpack_state() { return g_state; }
const char* langpack_problem(const char* file) {
    for (int i = 0; i < g_file_count && i < kFiles; i++)
        if (!strcasecmp(g_files[i].name, file)) return g_why[i] ? g_why[i] : nullptr;
    return nullptr;
}
const void* langpack_entry(uint32_t hash) { return g_state == Pack::On ? by_hook(hash) : nullptr; }
uint64_t langpack_memory() { return (g_room ? g_files[0].size : 0) + uint64_t{g_count} * sizeof(uint64_t); }
uint32_t langpack_swapped() { return g_swapped; }
void langpack_reset() {
    g_state = Pack::Looking, g_file_count = 0, g_room = nullptr, g_entries = nullptr, g_data = nullptr;
    g_count = g_checked = g_cursor = g_generation = g_swapped = 0, g_read = 0, g_whole = g_by_hook = false, g_waited = 0;
    for (const char*& w : g_why) w = nullptr;
    for (Asked& a : g_asked) a.ticket = -1;
    labels_also(nullptr);
}

}
}
