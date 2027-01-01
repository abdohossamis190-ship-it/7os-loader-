// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace pe {

constexpr int kShotWide = 1920, kShotHigh = 1080;
constexpr size_t kScreenBytes = 0x1fe0000;

struct ScreenEyes { uint8_t was[12][64]; };
bool screen_look(const uint8_t* screen, ScreenEyes* eyes);
bool screen_is_hdr(const uint8_t* screen);
void screen_halve(const uint8_t* screen, bool hdr, uint32_t* out);
void screen_colours(uint32_t* px, bool hdr);

}
}
