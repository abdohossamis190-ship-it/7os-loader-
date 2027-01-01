// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stdint.h>

#include "../../host/core/who.h"
#include "abi.h"
#include "image.h"

namespace vp {
namespace pe {

uint32_t guard_add(const char* file, const Image* image);
void guard_state(uint32_t mod, uint32_t state, const char* why);
uint32_t guard_at(uint64_t address);
template <class R, class... A> uint32_t guard_at(MsFn<R, A...> fn) { return guard_at(reinterpret_cast<uint64_t>(fn)); }
uint32_t pc_site_mod(uint32_t rva);
bool guard_returns(uint64_t address, uint32_t* mod);
void guard_asked();
void guard_note(uint32_t mod, const char* note);

class Inside {
public:
    Inside(uint32_t mod, uint32_t does) : before_(who()) {
        if (mod) who_set(mod | does << 8);
    }
    ~Inside() { who_set(before_); }
    Inside(const Inside&) = delete;
    Inside& operator=(const Inside&) = delete;

private:
    const uint32_t before_;
};

}
}
