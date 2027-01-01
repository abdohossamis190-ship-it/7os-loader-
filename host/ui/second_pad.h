// After the second controller patch by swagboy1612598-ux (GPL-3.0-or-later), rewritten. See THIRD-PARTY.md.
#pragma once
#include <stdint.h>

namespace vp {

struct SecondPadCalls {
    int (*read)(int handle, void* data);
    int (*open)(int user, int type, int index, const void* how);
    int (*close)(int handle);
    int (*handle)(int user, int type, int index);
    int (*users)(int32_t users[4]);
    int (*first)(int* user);
};
void second_pad_install(const SecondPadCalls& calls, void (*say)(const char*));

struct SecondPad { uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; };
bool second_pad_state(uint32_t now_ms, SecondPad* out);

constexpr uint32_t kSecondPadLook = 2000;
constexpr int kSecondPadFailures = 30;

}
