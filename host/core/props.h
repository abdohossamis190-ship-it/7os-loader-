#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {

struct PropsGame {
    uint64_t make_buffer, set_picture;
    uint64_t cards;
    uint64_t take_constants, constants;
    uint64_t lock_take, lock_release;
    bool (*readable)(uint64_t, uint64_t);
    void* (*take)(size_t);
};
void props_use(const PropsGame& game);
const PropsGame& props_game();
bool props_known();

bool props_room(size_t bytes);
bool props_work_room(uint64_t work, size_t kept);
bool props_buffer_room(size_t bytes);
uint32_t* props_card();
void* props_constants(size_t bytes);

}
