// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stdint.h>

namespace vp {

struct CarGame { uint64_t columns, places, stores; };
void cars_install(const CarGame& game);
uint64_t car_part(uint32_t car, uint32_t kind);

}
