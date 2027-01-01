#pragma once
#include <stdint.h>

#include "pc_money.h"

namespace vp {
namespace pe {

constexpr uint32_t kPcMakeBuffer = 0x6EBAA0, kPcTakeConstants = 0x0F9F00, kPcSetPicture = 0x293E90, kPcFindSlot = 0x4F29860;
constexpr uint32_t kPcPictureName = 0x4F66800, kPcPictureText = 0x1BD1F0, kPcPictureStart = 0x274DD60;
constexpr uint32_t kPcPicturesCode = 0x2899805, kPcPictures = 0x78D5450;
constexpr uint32_t kPcTexturesCode = 0x2AF0CD, kPcTextures = 0xAB42E88, kPcTexturesSize = 0x88;
constexpr uint32_t kPcNameSeed = 0x99FED30, kPcConstantsFlag = 0x760E17C;

bool pc_props_knows(uint32_t rva);
void pc_props_install(uint64_t base);
uint64_t pc_props_call(PcCall which);

extern bool g_pc_props_due;
void pc_props_read(uint64_t from, uint64_t n);

struct PcPropsCount { uint32_t buffers, reused, mended, notes, refused, pictures, failed, kept; uint64_t bytes; };
const PcPropsCount& pc_props_count();
void pc_props_paint();

}
}
