// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include <vector>

namespace vp {
namespace pe {

std::vector<uint8_t> png_write(const uint8_t* rgb, int w, int h);
std::vector<uint8_t> deflate(const uint8_t* from, size_t n);

}
}
