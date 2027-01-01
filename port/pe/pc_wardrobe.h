#pragma once
#include "pc_money.h"

namespace vp {
namespace pe {

constexpr uint32_t kPcKitOf = 0x65FB0, kPcOutfitOf = 0x3E479A0, kPcKitTag = 0x3E47C30;
constexpr uint32_t kPcUnlockFind = 0x93E950;
constexpr uint32_t kPcSetList = 0x1143140, kPcSetOf = 0x1143180;
constexpr uint32_t kPcVestOff = 0x2B84920, kPcVestOffInner = 0x2F7BDC0;
constexpr uint32_t kPcStripJump = 0x3E99E10, kPcStrip = 0x5B76850;
constexpr uint32_t kPcItemOf = 0x5416470;
constexpr uint32_t kPcUnlocks = 0xA922F90;

void pc_wardrobe_install(uint64_t image);
void pc_wardrobe_frame();
bool pc_wardrobe_opens(uint64_t at, uint64_t n);
uint64_t pc_wardrobe_call(PcCall which);

}
}
