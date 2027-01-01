#pragma once
#include <stdint.h>

#include "pc_money.h"

namespace vp {
namespace pe {

constexpr uint32_t kPcScreensCode = 0x04C2BA0, kPcScreens = 0x74F8AE8;
constexpr uint32_t kPcEventsCode = 0x131C0E4, kPcEvents = 0x7C228A0;

constexpr uint32_t kPcDoorCardsCode = 0x135EF45, kPcDoorCards = 0x7C22890;
constexpr uint32_t kPcLitEntity = 0x350170, kPcLampOf = 0x5162130, kPcLightOf = 0x7C11B0, kPcLightUse = 0x3C24D19, kPcLightsSwitch = 0x5EFB3B0;
constexpr uint32_t kPcLamps = 0xABBF3B0, kPcLampsSize = 32 * 0x238;

bool pc_home_knows(uint32_t rva);
void pc_home_install();
uint64_t pc_home_call(PcCall which);

}
}
