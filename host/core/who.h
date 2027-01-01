// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stdint.h>

#include "../../payload/head.h"
#include "spawn.h"

extern "C" __attribute__((visibility("hidden"))) VpGuard vp_guard;

namespace vp {

inline uint32_t who() { return vp_guard.now && vp_guard.thread == thread_base() ? vp_guard.now : 0; }
inline void who_set(uint32_t who) {
    vp_guard.thread = thread_base();
    __atomic_store_n(&vp_guard.now, who, __ATOMIC_RELEASE);
    if (who) vp_guard.last = who;
}
inline const VpMod* who_mod(uint32_t who) { return who & 0xff ? &vp_guard.mod[(who & 0xff) - 1] : nullptr; }

}
