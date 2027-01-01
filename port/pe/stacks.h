// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace pe {

constexpr size_t kStackGuard = 0x4000;
uint8_t* stack_new(size_t size);
void stack_done(uint8_t* stack);

}
}
