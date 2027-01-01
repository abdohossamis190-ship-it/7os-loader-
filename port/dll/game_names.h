// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace vp {

const char* vehicle_names();
const char* ped_names();
const char* odd_picture(const char* vehicle);
const uint32_t* shop_items(int* count);
uint64_t item_picture(uint32_t item);
uint64_t thing_picture(uint64_t model);

}
