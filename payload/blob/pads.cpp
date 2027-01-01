// After the second controller patch by swagboy1612598-ux (GPL-3.0-or-later), rewritten. See THIRD-PARTY.md.
#include "pads.h"

#include "host_slots.h"
#include "ime.h"
#include "second_pad.h"

extern "C" void logLine(const char* text);

namespace vp {
namespace {

template <class F> F* at(uint64_t slot) { return *reinterpret_cast<F* const*>(slot); }
bool all_there() {
    constexpr int kTries = 5;
    static bool there;
    static int tries;
    if (there || tries == kTries) return there;
    tries++;
    constexpr uint64_t kSlots[] = {VP_SLOT_scePadOpen, VP_SLOT_scePadClose, VP_SLOT_sceUserServiceGetLoginUserIdList, VP_SLOT_sceUserServiceGetInitialUser};
    for (const uint64_t slot : kSlots)
        if (!slot_has_code(slot)) return false;
    return there = true;
}
constexpr int kNotYet = -1;
int pad_open(int user, int type, int index, const void* how) { return at<int(int, int, int, const void*)>(VP_SLOT_scePadOpen)(user, type, index, how); }
int pad_close(int handle) { return at<int(int)>(VP_SLOT_scePadClose)(handle); }
int people(int32_t users[4]) { return at<int(int32_t*)>(VP_SLOT_sceUserServiceGetLoginUserIdList)(users); }
int first(int* user) { return all_there() ? at<int(int*)>(VP_SLOT_sceUserServiceGetInitialUser)(user) : kNotYet; }

}

void pads_install(uint64_t read, uint64_t handle) {
    second_pad_install({reinterpret_cast<int (*)(int, void*)>(read), pad_open, pad_close, reinterpret_cast<int (*)(int, int, int)>(handle), people, first}, &logLine);
}

}
