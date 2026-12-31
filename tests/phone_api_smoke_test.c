#include "7osphoneapi.h"

int phone_api_smoke_test(void) {
    static const uint8_t rgba[128u * 128u * 4u] = {0};
    const uint64_t icon = phoneAppIconAdd(rgba);
    if (!icon) return 0;
    if (phoneAppAdd(0, icon) != 0) return 0;
    if (phoneAppAdd(0x70000001u, 0) != 0) return 0;
    if (!phoneAppAdd(0x70000001u, icon)) return 0;
    if (phoneAppPoll(0x70000001u) < 0) return 0;
    return phoneAppRemove(0x70000001u);
}
