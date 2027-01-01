#pragma once
#include "pc_money.h"

namespace vp {
namespace pe {

constexpr uint32_t kPcDeadFor = 0x4CB5D0, kPcDeathComp = 0x4CB600, kPcGameClock = 0x4CB620;
constexpr uint32_t kPcDamageRequest = 0x1BFC6F0;
constexpr uint32_t kPcBulletsInArea = 0x253D090, kPcBulletsCount = 0x253D4C0;
constexpr uint32_t kPcDamageTake = 0x33A8E00, kPcDamageMay = 0x33A9680;
constexpr uint32_t kPcBullets = 0x7641430, kPcLimbs = 0xAB56D88;

void pc_damage_install(uint64_t image);
void pc_damage_frame();
uint64_t pc_damage_call(PcCall which);

}
}
