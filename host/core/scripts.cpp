// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#include "scripts.h"

#include <string.h>

#include "spawn.h"

namespace vp {
namespace {

constexpr uint64_t kThreadRoot = 0x270, kThreadName = 0x2B8, kThreadState = 0x34C, kThreadId = 0x350;
constexpr uint8_t kEnding = 4, kDead = 7;
constexpr uint64_t kProgramName = 0x10, kTypeCount = 0x2C;
constexpr uint32_t kMostThreads = 256, kMostImports = 512;
constexpr int kBooks = 3, kPatience = 20000;
constexpr uint64_t kTidying = 0x38, kTidied = 0x39A0;

ScriptsGame g_game;

template <class T> T at(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
bool pointer(uint64_t p) { return p > 0xFFFF && !(p >> 47) && p % 8 == 0; }

uint64_t used_by(uint64_t root, uint32_t name) {
    const TypeRange* ranges = nullptr;
    const uint32_t count = pointer(root) ? script_ranges(root, &ranges) : 0;
    if (!count) return 0;
    if (at<uint32_t>(root + kProgramName) == name) return root;
    for (uint32_t i = 1; i < count && i < kMostImports; i++)
        if (static_cast<uint32_t>(ranges[i].unknown) == name) return pointer(ranges[i].module) ? ranges[i].module : 0;
    return 0;
}
uint64_t program_of(uint32_t name) {
    const uint64_t list = g_game.pool ? at<uint64_t>(g_game.pool) : 0;
    const uint32_t count = pointer(list) ? at<uint16_t>(g_game.count) : 0;
    for (uint32_t i = 0; i < count && i < kMostThreads; i++) {
        const uint64_t thread = at<uint64_t>(list + i * 8ull);
        if (!pointer(thread) || !at<uint32_t>(thread + kThreadId)) continue;
        const uint8_t state = at<uint8_t>(thread + kThreadState);
        const uint64_t root = at<uint64_t>(thread + kThreadRoot);
        if ((state >= kEnding && state <= kDead) || !pointer(root) || at<uint32_t>(root + kProgramName) != at<uint32_t>(thread + kThreadName)) continue;
        if (const uint64_t program = used_by(root, name)) return program;
    }
    return 0;
}
uint64_t turn_now() {
    uint64_t turn = 1;
    for (int i = 0; i < kBooks; i++) {
        const uint64_t book = g_game.heaps ? at<uint64_t>(g_game.heaps + static_cast<uint64_t>(i) * 8) : 0;
        if (!pointer(book) || __atomic_load_n(reinterpret_cast<const uint8_t*>(book + kTidying), __ATOMIC_ACQUIRE)) return 0;
        turn += __atomic_load_n(reinterpret_cast<const uint64_t*>(book + kTidied), __ATOMIC_ACQUIRE);
    }
    return turn;
}

}

void scripts_install(const ScriptsGame& game) { g_game = game; }

uint64_t scripts_type(const ScriptType& type) {
    const uint64_t program = program_of(type.program), types = program ? at<uint64_t>(program + kModuleTypes) : 0;
    const uint32_t count = pointer(types) ? at<uint32_t>(program + kTypeCount) : 0;
    const auto is = [&](uint32_t i) { return i < count && at<uint64_t>(types + uint64_t{i} * kTypeSize + kTypeHash) == type.identity; };
    for (uint32_t d = 0; d < count; d++) {
        if (is(type.near_to + d)) return types + uint64_t{type.near_to + d} * kTypeSize;
        if (is(type.near_to - d)) return types + uint64_t{type.near_to - d} * kTypeSize;
    }
    return 0;
}

bool scripts_heap(ScriptHeap* out) {
    const uint64_t begin = g_game.heap ? at<uint64_t>(g_game.heap) : 0;
    if (!pointer(begin)) return false;
    *out = {begin, begin + g_game.heap_size, turn_now()};
    for (int i = 0; !out->turn && i < kPatience; i++) __builtin_ia32_pause(), out->turn = turn_now();
    return out->turn != 0;
}
bool scripts_still(const ScriptHeap& heap) { return turn_now() == heap.turn; }

bool scripts_object(const ScriptHeap& heap, uint64_t p, uint64_t type, uint32_t size) {
    return p % 8 == 0 && p >= heap.begin && p < heap.end && heap.end - p >= 8ull + size && type && (at<uint64_t>(p) & kScriptHeader) == type;
}
bool scripts_array(const ScriptHeap& heap, uint64_t p, uint64_t element, uint32_t size, ScriptArray* out) {
    if (!scripts_object(heap, p, g_game.array_type, kArrayItems - 8) || at<uint32_t>(p + 0x10) != size || (element && at<uint64_t>(p + kArrayElement) != element)) return false;
    *out = {reinterpret_cast<const uint8_t*>(p + kArrayItems), at<uint32_t>(p + 8)};
    return uint64_t{out->length} * size <= heap.end - p - kArrayItems;
}
uint64_t scripts_array_type() { return g_game.array_type; }

}
