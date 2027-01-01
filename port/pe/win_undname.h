// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace pe {

enum : uint32_t { kNoMsKeywords = 2, kNoReturns = 4, kNoThis = 0x60, kNoReach = 0x80, kNoMember = 0x200, kNameOnly = 0x1000, kNoArguments = 0x2000, kTypeOnly = 0x10000 };
size_t undecorate(const char* name, char* out, size_t cap, uint32_t flags);

}
}
