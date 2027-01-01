// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#include "stacks.h"

#include <stdlib.h>

namespace vp {
namespace pe {
namespace {

struct Stack { uint8_t* at; size_t size; bool used; Stack* next; };
Stack* g_stacks;

}

uint8_t* stack_new(size_t size) {
    for (Stack* s = g_stacks; s; s = s->next)
        if (!s->used && s->size >= size && s->size / 2 <= size) return s->used = true, s->at;
    Stack* const s = static_cast<Stack*>(calloc(1, sizeof(Stack)));
    uint8_t* const block = s ? static_cast<uint8_t*>(malloc(size + kStackGuard)) : nullptr;
    if (!block) return free(s), nullptr;
    s->at = reinterpret_cast<uint8_t*>((reinterpret_cast<uint64_t>(block) + kStackGuard - 1) & ~uint64_t{kStackGuard - 1});
    s->size = size, s->used = true, s->next = g_stacks;
    g_stacks = s;
    return s->at;
}
void stack_done(uint8_t* stack) {
    for (Stack* s = g_stacks; s; s = s->next)
        if (s->at == stack) s->used = false;
}

}
}
