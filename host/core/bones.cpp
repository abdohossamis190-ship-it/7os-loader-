#include "bones.h"

#include <string.h>

#include "posetree.h"

namespace vp {
namespace {

BoneGame g_game;
constexpr uint64_t kMatrix = 0x08;
struct Four { float v[4]; };
using Vector = float __attribute__((vector_size(16)));

template <class T> T at(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
template <class F> F* fn(uint64_t p) { return reinterpret_cast<F*>(p); }
bool pointer(uint64_t p) { return p >= 0x10000 && !(p >> 47); }
bool has(uint64_t skeleton, int bone) { return pointer(skeleton) && bone >= 0 && static_cast<uint32_t>(bone) < skeleton_bones(skeleton); }
float root(float v) {
    __asm__("sqrtss %0, %0" : "+x"(v));
    return v;
}

Four turn_of(const float m[12]) {
    const float x = m[0], y = m[5], z = m[10];
    const float size[4] = {1 + x - y - z, 1 + y - x - z, 1 + z - x - y, 1 + x + y + z};
    int most = 3;
    for (int i = 0; i < 3; i++) if (size[i] > size[most]) most = i;
    const float s = root(size[most]) * 2;
    if (!(s > 0)) return {{0, 0, 0, 1}};
    const float xy = (m[1] + m[4]) / s, xz = (m[2] + m[8]) / s, yz = (m[6] + m[9]) / s;
    const float wx = (m[6] - m[9]) / s, wy = (m[8] - m[2]) / s, wz = (m[1] - m[4]) / s, own = s / 4;
    switch (most) {
    case 0: return {{own, xy, xz, wx}};
    case 1: return {{xy, own, yz, wy}};
    case 2: return {{xz, yz, own, wz}};
    default: return {{wx, wy, wz, own}};
    }
}
Four times(const Four& a, const Four& b) {
    const float *p = a.v, *q = b.v;
    return {{p[3] * q[0] + p[0] * q[3] + p[1] * q[2] - p[2] * q[1], p[3] * q[1] - p[0] * q[2] + p[1] * q[3] + p[2] * q[0],
             p[3] * q[2] + p[0] * q[1] - p[1] * q[0] + p[2] * q[3], p[3] * q[3] - p[0] * q[0] - p[1] * q[1] - p[2] * q[2]}};
}

}

void bones_install(const BoneGame& game) { g_game = game; }

int bones_find(uint64_t skeleton, uint32_t name) {
    if (!g_game.bone_of || !pointer(skeleton)) return -1;
    const uint64_t r = fn<uint64_t(uint64_t, uint32_t)>(g_game.bone_of)(skeleton, name);
    const int bone = static_cast<int>(r >> 32);
    return (r & 1) && has(skeleton, bone) ? bone : -1;
}
bool bones_where(uint64_t skeleton, int bone, float out[4]) {
    if (!g_game.world_pos || !pointer(skeleton) || (bone != -1 && !has(skeleton, bone))) return false;
    const Vector v = fn<Vector(uint64_t, int)>(g_game.world_pos)(skeleton, bone);
    return memcpy(out, &v, sizeof v), true;
}
bool bones_turn(uint64_t skeleton, int bone, float out[4]) {
    if (!g_game.bone_pose || !has(skeleton, bone)) return false;
    alignas(32) Four pose[4] = {};
    fn<void(Four*, uint64_t, int)>(g_game.bone_pose)(pose, skeleton, bone);
    const uint64_t matrix = at<uint64_t>(skeleton + kMatrix);
    float axes[12];
    if (pointer(matrix)) memcpy(axes, reinterpret_cast<const void*>(matrix), sizeof axes), pose[0] = times(turn_of(axes), pose[0]);
    return memcpy(out, pose[0].v, sizeof pose[0].v), true;
}
bool bones_see(uint64_t skeleton, int bone) {
    if (!g_game.see_bone || !has(skeleton, bone)) return false;
    return fn<void(uint64_t, int)>(g_game.see_bone)(skeleton, bone), true;
}
bool bones_update(uint64_t skeleton) {
    if (!g_game.skel_update || !pointer(skeleton) || !skeleton_bones(skeleton)) return false;
    return fn<void(uint64_t)>(g_game.skel_update)(skeleton), true;
}
bool bones_param(uint64_t store, uint32_t name, float value) {
    if (!g_game.set_param || !pointer(store) || store & 7 || value - value != 0) return false;
    return fn<void(uint64_t, uint32_t, float)>(g_game.set_param)(store, name, value), true;
}
uint64_t bones_moves() {
    const uint64_t tables = g_game.moves ? at<uint64_t>(g_game.moves) : 0;
    return pointer(tables) ? tables : 0;
}
uint64_t bones_move(uint64_t table, uint32_t name) {
    return g_game.move_of && pointer(table) ? fn<uint64_t(uint64_t, uint32_t)>(g_game.move_of)(table, name) : 0;
}
bool bones_types(BoneTypes* out) {
    if (!g_game.type_look || !g_game.type_motion || !g_game.type_store) return false;
    *out = {at<uint8_t>(g_game.type_look), at<uint8_t>(g_game.type_motion), at<uint8_t>(g_game.type_store)};
    return true;
}

}
