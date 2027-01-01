#include "pc_bones.h"

#include <initializer_list>
#include <string.h>

#include "../../host/core/bones.h"
#include "../win32/pcimage.h"
#include "abi.h"

namespace vp {
namespace pe {
namespace {

uint64_t g_image;

uint8_t skeleton_bone(uint64_t skeleton, uint32_t name, int* out) {
    const int bone = bones_find(skeleton, name);
    if (out) *out = bone;
    return bone >= 0;
}
float* bone_where(uint64_t skeleton, float* out, int bone) {
    if (out && !bones_where(skeleton, bone, out)) memset(out, 0, 4 * sizeof(float));
    return out;
}
float* bone_turn(uint64_t skeleton, float* out, int bone) {
    constexpr float kStill[4] = {0, 0, 0, 1};
    if (out && !bones_turn(skeleton, bone, out)) memcpy(out, kStill, sizeof kStill);
    return out;
}
void see_bone(uint64_t skeleton, int bone) { bones_see(skeleton, bone); }
void skel_update(uint64_t skeleton) { bones_update(skeleton); }
void set_param(uint64_t store, uint32_t name, float value) { bones_param(store, name, value); }

template <class T> void show(uint32_t rva, T v) { memcpy(reinterpret_cast<void*>(g_image + rva), &v, sizeof v); }

}

void pc_bones_install(uint64_t image) {
    g_image = image;
    pc_bones_frame();
    pc_known(kPcMoves, sizeof(uint64_t));
    BoneTypes types;
    if (!bones_types(&types)) return;
    for (const uint32_t rva : {kPcTypeMotion, kPcTypeStore, kPcTypeLook}) pc_known(rva, 1);
}
void pc_bones_frame() {
    if (!g_image) return;
    show(kPcMoves, bones_moves());
    BoneTypes types;
    if (bones_types(&types)) show(kPcTypeMotion, types.motion), show(kPcTypeStore, types.store), show(kPcTypeLook, types.look);
}
uint64_t pc_bones_call(PcCall which) {
    switch (which) {
    case PcCall::SkeletonBone: return reinterpret_cast<uint64_t>(&Ms<&skeleton_bone>::call);
    case PcCall::SeeBone: return reinterpret_cast<uint64_t>(&Ms<&see_bone>::call);
    case PcCall::BoneWhere: return reinterpret_cast<uint64_t>(&Ms<&bone_where>::call);
    case PcCall::BoneTurn: return reinterpret_cast<uint64_t>(&Ms<&bone_turn>::call);
    case PcCall::MoveOf: return reinterpret_cast<uint64_t>(&Ms<&bones_move>::call);
    case PcCall::SkelUpdate: return reinterpret_cast<uint64_t>(&Ms<&skel_update>::call);
    case PcCall::SetParam: return reinterpret_cast<uint64_t>(&Ms<&set_param>::call);
    default: return 0;
    }
}

}
}
