#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

struct TextStore { uint64_t at, take, leave; };
enum class Texts { None, Empty, There };

void texts_install(const TextStore& store, void (*log)(const char*));
Texts texts_state();
bool text_put(uint32_t hash, const void* entry);
bool text_drop(uint32_t hash);
bool texts_changed();
bool texts_sweep(uint32_t* cursor, uint32_t groups, uint64_t (*pick)(uint32_t hash, uint64_t now));
uint32_t texts_generation();

}
}
