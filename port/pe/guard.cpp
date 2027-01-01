// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#include "guard.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace vp {
namespace pe {
namespace {

const Image* g_images[VP_MODS];

}

uint32_t guard_add(const char* file, const Image* image) {
    uint32_t i = 0;
    while (i < vp_guard.count && strcasecmp(vp_guard.mod[i].file, file)) i++;
    if (i == VP_MODS) return 0;
    if (i == vp_guard.count) snprintf(vp_guard.mod[i].file, sizeof vp_guard.mod[i].file, "%s", file), vp_guard.count++;
    g_images[i] = image;
    guard_state(i + 1, VP_MOD_STARTS, "");
    return i + 1;
}
void guard_state(uint32_t mod, uint32_t state, const char* why) {
    if (!mod) return;
    VpMod& m = vp_guard.mod[mod - 1];
    snprintf(m.why, sizeof m.why, "%s", why), m.state = state;
    __atomic_add_fetch(&vp_guard.changes, 1, __ATOMIC_RELEASE);
}
uint32_t guard_at(uint64_t address) {
    for (uint32_t i = 0; i < vp_guard.count; i++)
        if (g_images[i] && g_images[i]->holds(address)) return i + 1;
    return 0;
}
bool guard_returns(uint64_t address, uint32_t* mod) {
    const uint32_t at = guard_at(address);
    if (!at) return false;
    const Image& m = *g_images[at - 1];
    const FunctionRow* const f = function_at(m, address);
    if (!f || f->begin == address - reinterpret_cast<uint64_t>(m.base)) return false;
    return *mod = at, true;
}
void guard_asked() {
    if (vp_guard.crash != VP_CRASH_NONE) return;
    vp_guard.culprit = who() & 0xff, snprintf(vp_guard.note, sizeof vp_guard.note, "it closed the game on purpose");
    __atomic_store_n(&vp_guard.crash, VP_CRASH_ASKED, __ATOMIC_RELEASE);
}
void guard_note(uint32_t mod, const char* note) {
    if (vp_guard.crash != VP_CRASH_NONE) return;
    vp_guard.culprit = mod, snprintf(vp_guard.note, sizeof vp_guard.note, "%s", note);
    __atomic_store_n(&vp_guard.crash, VP_CRASH_NOTED, __ATOMIC_RELEASE);
}

}
}
