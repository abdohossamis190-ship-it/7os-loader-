#pragma once
#include <stdint.h>

namespace vp {

struct BoneGame {
    uint64_t bone_of, world_pos, bone_pose, see_bone, skel_update, set_param, move_of;
    uint64_t moves;
    uint64_t type_look, type_motion, type_store;
};
void bones_install(const BoneGame& game);

int bones_find(uint64_t skeleton, uint32_t name);
bool bones_where(uint64_t skeleton, int bone, float out[4]);
bool bones_turn(uint64_t skeleton, int bone, float out[4]);
bool bones_see(uint64_t skeleton, int bone);
bool bones_update(uint64_t skeleton);
bool bones_param(uint64_t store, uint32_t name, float value);
uint64_t bones_moves();
uint64_t bones_move(uint64_t table, uint32_t name);
struct BoneTypes { uint8_t look, motion, store; };
bool bones_types(BoneTypes* out);

}
