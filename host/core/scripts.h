// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stdint.h>

namespace vp {

struct ScriptsGame {
    uint64_t pool, count;
    uint64_t heap, heap_size;
    uint64_t heaps;
    uint64_t array_type;
};
void scripts_install(const ScriptsGame& game);

constexpr uint64_t kScriptHeader = ~uint64_t{0} >> 8;
struct ScriptType { uint32_t program, near_to; uint64_t identity; };
uint64_t scripts_type(const ScriptType& type);

struct ScriptHeap { uint64_t begin, end, turn; };
bool scripts_heap(ScriptHeap* out);
bool scripts_still(const ScriptHeap& heap);

bool scripts_object(const ScriptHeap& heap, uint64_t p, uint64_t type, uint32_t size);
struct ScriptArray { const uint8_t* items; uint32_t length; };
bool scripts_array(const ScriptHeap& heap, uint64_t p, uint64_t element, uint32_t size, ScriptArray* out);
uint64_t scripts_array_type();
constexpr uint64_t kArrayElement = 0x20, kArrayItems = 0x28;

}
