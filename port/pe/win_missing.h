// Partly from GoodLoader (GPL-3.0), derived from VIModLoader. See THIRD-PARTY.md.
#pragma once
#include <stdint.h>
namespace vp { namespace pe {
struct Failure { uint64_t value; uint32_t error; };
Failure missing_fails(const char* dll, const char* name);
}}
