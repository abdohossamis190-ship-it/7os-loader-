#pragma once
#include "pc_money.h"

namespace vp {
namespace pe {

constexpr uint32_t kPcSkeletonBone = 0x746E0;
constexpr uint32_t kPcMoveOf = 0x13D7DC0;
constexpr uint32_t kPcSeeBone = 0x19B86A0;
constexpr uint32_t kPcSkelUpdate = 0x4DA4DB0;
constexpr uint32_t kPcSetParam = 0x4F95310;
constexpr uint32_t kPcBoneWhere = 0x4FB4F10, kPcBoneTurn = 0x5129280;
constexpr uint32_t kPcMoves = 0xABB6490;
constexpr uint32_t kPcTypeMotion = 0x99A9FE8, kPcTypeStore = 0xA95DF30, kPcTypeLook = 0xABC3B18;

void pc_bones_install(uint64_t image);
void pc_bones_frame();
uint64_t pc_bones_call(PcCall which);

}
}
