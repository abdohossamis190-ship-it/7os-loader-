// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace pe {

const uint8_t* resource_find(const uint8_t* base, size_t size, const wchar_t* type, const wchar_t* name, uint16_t language, uint32_t* error);

}
}
